#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Build the complete CXC CPU compiler twice in one explicitly recorded stage."""
import argparse
import hashlib
import struct
from concurrent.futures import ThreadPoolExecutor
import json
import os
import re
import subprocess
import sys
import time
from pathlib import Path

SCHEMA="cxc.native-self-bootstrap.v2"
STAGES={"S40":"ordinary-native","S40strict":"strict"}
MAKE_QUERY='include frontend_source_sets.mk\n.PHONY: s40-native-sources\ns40-native-sources:\n\t@printf "%s\\n" $(CXC_NATIVE_SOURCE_IDS)\n'
MAX_UNITS=4096
MAX_REPORT=32*1024*1024
TIMEOUT=900

def json_file(path):
    if not path.is_file() or path.is_symlink() or path.stat().st_size>MAX_REPORT:
        return None
    try:
        return json.loads(path.read_text(encoding="utf-8"))
    except (OSError,UnicodeError,ValueError):
        return None

def json_lines(path):
    if not path.is_file() or path.is_symlink() or path.stat().st_size>MAX_REPORT:
        return []
    try:
        return [json.loads(line) for line in path.read_text(encoding="utf-8").splitlines()]
    except (OSError,UnicodeError,ValueError):
        return []

def invoke(argv, cwd, raw, *, stdin=None, env=None, expected=0):
    argv=list(map(str,argv)); raw.parent.mkdir(parents=True,exist_ok=True)
    t=time.monotonic_ns()
    try:
        result=subprocess.run(argv,cwd=cwd,input=stdin,env=env,capture_output=True,timeout=TIMEOUT)
        rc=result.returncode; stdout=result.stdout; stderr=result.stderr; timed_out=False
    except subprocess.TimeoutExpired as ex:
        rc=None; stdout=ex.stdout or b""; stderr=ex.stderr or b""; timed_out=True
    except OSError as ex:
        rc=None; stdout=b""; stderr=str(ex).encode(); timed_out=False
    elapsed=time.monotonic_ns()-t
    out=raw.with_suffix(".stdout");err=raw.with_suffix(".stderr")
    out.write_bytes(stdout);err.write_bytes(stderr)
    return {"argv":argv,"cwd":str(cwd),"rc":rc,"elapsedNs":elapsed,"timedOut":timed_out,
            "stdout":str(out),"stderr":str(err),"accepted":rc==expected},stdout

def inventory(root, output):
    env={k:v for k,v in os.environ.items() if k not in
         ("MAKE","CXC_NATIVE_SOURCE_IDS","MAKEFLAGS","MFLAGS","MAKEOVERRIDES","MAKEFILES","GNUMAKEFLAGS")}
    command=["make","--no-print-directory","-f","-","s40-native-sources"]
    rec,data=invoke(command,root/"dev",output/"manifest",stdin=MAKE_QUERY.encode(),env=env)
    if not rec["accepted"]:
        raise ValueError("actual Native Make source inventory failed; see manifest.stderr")
    ids=data.decode("ascii").splitlines()
    return build_inventory(root,ids),rec

def safe_source_id(ident):
    return (isinstance(ident,str) and re.fullmatch(r"[A-Za-z0-9_][A-Za-z0-9_/-]*",ident)
            and all(x not in ("",".","..") for x in ident.split("/")))

def source_relative(ident):
    return {"entry/cxc":"dev/cxc.cpp","entry/cxc_native":"dev/cppgm.cpp"}.get(ident,"dev/src/"+ident+".cpp")

def source_flags(ident):
    return ["-Dmain=cxc_native_main"] if ident=="entry/cxc_native" else []

def build_inventory(root, ids):
    keys=["entry/cxc","entry/cxc_native",*ids]
    if not ids or len(keys)>MAX_UNITS or len(set(keys))!=len(keys):
        raise ValueError("invalid actual Native CXC source inventory")
    selected=[]
    for ident in keys:
        if not safe_source_id(ident):
            raise ValueError("invalid actual source id: "+ident)
        rel,flags=source_relative(ident),source_flags(ident)
        candidate=root/rel
        actual=candidate.resolve(strict=True)
        if not actual.is_relative_to(root) or actual!=candidate or not actual.is_file():
            raise ValueError("not a direct real source in selected source tree: "+rel)
        selected.append({"id":ident,"relative":rel,"source":str(actual),"flags":flags,
                         "sourceBytes":actual.stat().st_size})
    return selected

def blank_generation(count):
    return {"producer":None,"version":None,"actions":[],"attempted":0,"accepted":0,
            "notAttempted":count,"link":None,"binary":None,"test":None}

def sha256(path):
    digest=hashlib.sha256()
    with Path(path).open("rb") as stream:
        for chunk in iter(lambda:stream.read(1024*1024),b""):
            digest.update(chunk)
    return digest.hexdigest()

def elf_file(path, executable=False):
    if not path.is_file() or path.is_symlink():
        return False
    with path.open("rb") as f:
        h=f.read(64)
    if len(h)!=64 or h[:7]!=b"\x7fELF\x02\x01\x01":
        return False
    kind,machine,version=struct.unpack_from("<HHI",h,16)
    if kind!=(2 if executable else 1) or machine!=62 or version!=1:
        return False
    # A header prefix alone cannot witness an object or a linked image.
    offset=struct.unpack_from("<Q",h,32 if executable else 40)[0]
    stride,count=struct.unpack_from("<HH",h,54 if executable else 58)
    return offset>=64 and stride==(56 if executable else 64) and count>0 and offset+count*stride<=path.stat().st_size

def ordinary_object_accepted(action,diagnostic,dependency,object_path):
    if action.get("rc")!=0 or not elf_file(object_path) or not isinstance(diagnostic,dict) or not isinstance(dependency,dict):
        return False
    argv=action.get("argv",[])
    required=("--backend=native","--target=linux","--compile-device=cpu","-std=c++29",
              "-nostdinc","-nostdinc++","-ffreestanding","--sdk-component=freestanding-runtime","-c")
    if any(argv.count(flag)!=1 for flag in required) or any(
            a.startswith(("--strict","--safety-report")) or
            a.startswith("--backend=") and a!="--backend=native" for a in argv):
        return False
    source=action.get("source")
    if (not source or argv[-4:]!=["-c",source,"-o",str(object_path)] or
            action.get("object")!=str(object_path) or
            diagnostic.get("schema")!="cxc.native-diagnostic-facts.v1" or
            diagnostic.get("frontend")!="CXCfronted" or diagnostic.get("omittedDiagnostics")!=0 or
            dependency.get("schema")!="cxc.native-tu-dependencies.v1" or
            dependency.get("safety")!="ordinary-native" or dependency.get("cacheable") is not True or
            dependency.get("cxxEdition")!=29 or dependency.get("object")!=str(object_path) or
            dependency.get("objectBytes")!=object_path.stat().st_size):
        return False
    for facts in (diagnostic,dependency):
        if (facts.get("source")!=source or facts.get("target")!="linux-x64" or
                facts.get("accepted") is not True or facts.get("complete") is not True):
            return False
    inputs=dependency.get("inputs")
    return (isinstance(inputs,list) and all(isinstance(v,dict) for v in inputs) and
            any(v.get("path")==source and v.get("sha256")==action.get("sourceSha256")
                and v.get("sha256")==sha256(source) for v in inputs))

# Strict receipts bind the published sidecars to this invocation. Their hashes
# are evidence for replay, not an authorization to reuse another generation.
STRICT_IDS=("stage","generation","producer","producerSha256","sysroot","sdkComponent","sdkSha256")
INVALID=(OSError,KeyError,TypeError,ValueError,AttributeError,IndexError,RecursionError,struct.error)

def _record_bytes(value):
    return json.dumps(value,sort_keys=True,separators=(",",":"),ensure_ascii=True,allow_nan=False).encode()

def record_digest(value):
    return hashlib.sha256(_record_bytes(value)).hexdigest()

def action_digest(row):
    return record_digest({k:v for k,v in row.items() if k not in ("accepted","actionSha256")})

def unique_record(pairs):
    data=dict(pairs)
    if len(data)!=len(pairs):
        raise ValueError("duplicate proof field")
    return data

def direct_file(path):
    return path.is_file() and path.resolve(strict=True)==path and path.stat().st_nlink==1

def strict_json(path, *, lines=False):
    if not direct_file(path) or path.stat().st_size>MAX_REPORT:
        raise ValueError("missing or oversized proof file")
    raw=path.read_text(encoding="utf-8")
    if lines:
        return [json.loads(line,object_pairs_hook=unique_record) for line in raw.splitlines()]
    return json.loads(raw,object_pairs_hook=unique_record)

def strict_sdk_digest(sysroot):
    sdk=sysroot.parent
    manifest="share/cxc/sdk.json"
    desc=strict_json(sdk/manifest)
    files=desc["files"]
    if (sysroot!=sdk/"sysroot" or desc["schema"]!="cxc.sdk.v1" or desc["frontend"]!="bin/cxc" or
            desc["sysroot"]!="sysroot" or not isinstance(files,dict) or "bin/cxc" not in files or
            manifest in files or len(files)>MAX_UNITS):
        raise ValueError("invalid installed SDK identity")
    images={manifest:sha256(sdk/manifest)}
    for name in files:
        path=sdk/name
        if (not name or (name!="bin/cxc" and not name.startswith("sysroot/")) or
                not path.is_relative_to(sdk) or not path.is_file() or path.resolve(strict=True)!=path):
            raise ValueError("nonphysical installed SDK file: "+name)
        images[name]=sha256(path)
    return record_digest(images)

def strict_identity(producer,sysroot,component,output):
    if output.name not in ("generation1","generation2") or component not in ("freestanding-errno","freestanding-runtime"):
        raise ValueError("missing Strict generation or SDK component")
    if producer!=sysroot.parent/"bin/cxc" or producer.resolve(strict=True)!=producer:
        raise ValueError("Strict producer and SDK do not match")
    return dict(stage="S40strict",generation=int(output.name[-1]),producer=str(producer),
                producerSha256=sha256(producer),sysroot=str(sysroot),sdkComponent=component,
                sdkSha256=strict_sdk_digest(sysroot))

def base_command(producer,sysroot,component):
    cmd=[str(producer),"--backend=native","--target=linux","--compile-device=cpu",
         "-std=c++29",f"--sysroot={sysroot}","-nostdinc","-nostdinc++"]
    if component:
        cmd.extend([f"--sdk-component={component}","-ffreestanding"])
    return cmd

def compile_command(base,root,item,directory,strict,*,provider=None):
    cmd=[*base,"-O0","-fno-strict-aliasing",f"-I{root/'dev/src'}",*item["flags"]]
    if strict:
        cmd.append("--strict")
        if provider is not None:
            source,folder=provider
            cmd.extend([f"--strict-provider={source}",f"--strict-provider-dir={folder}"])
        cmd.append(f"--safety-report={directory/'safety.jsonl'}")
    return [*cmd,f"--diagnostic-facts={directory/'diagnostics.json'}",
            f"--dependency-facts={directory/'dependencies.json'}","-c",item["source"],"-o",str(directory/"unit.obj")]

def process_matches(row,argv,cwd,prefix):
    return (row["argv"]==list(map(str,argv)) and row["cwd"]==str(cwd) and
            type(row["rc"]) is int and row["rc"]==0 and row["timedOut"] is False and
            type(row["elapsedNs"]) is int and row["elapsedNs"]>0 and
            all(row[k]==str(prefix.with_suffix("."+k)) and direct_file(Path(row[k])) for k in ("stdout","stderr")))

def identity_matches(row,identity):
    return (type(row["generation"]) is int and all(row[key]==identity[key] for key in STRICT_IDS) and
            row["actionSha256"]==action_digest(row))

def empty_elf(stream,header,size):
    # An empty runtime image has no program segments, loadable sections,
    # non-null symbols or relocations. Verify the writer's five canonical
    # section records and payloads independently of the action digest.
    offset=struct.unpack_from("<Q",header,40)[0]
    if (size>4096 or header[24:40]!=bytes(16) or struct.unpack_from("<HHH",header,58)!=(64,5,3)
            or offset+5*64!=size):
        return False
    stream.seek(0)
    image=stream.read()
    headers=[struct.unpack_from("<IIQQQQIIQQ",image,offset+i*64) for i in range(5)]
    names=b"\0.symtab\0.strtab\0.shstrtab\0.note.GNU-stack\0"
    cursor=64
    expected=[(b".symtab",2,bytes(24),2,1,8,24),(b".strtab",3,b"\0",0,0,1,0),
              (b".shstrtab",3,names,0,0,1,0),(b".note.GNU-stack",1,b"",0,0,1,0)]
    if any(headers[0]):
        return False
    for h,(name,kind,data,link,info,align,stride) in zip(headers[1:],expected):
        if (h!=(names.index(name+b"\0"),kind,0,0,cursor,len(data),link,info,align,stride) or
                image[cursor:cursor+len(data)]!=data):
            return False
        cursor+=len(data)
    return cursor<=offset and offset-cursor<8 and not any(image[cursor:offset])

# All or none. A zero count in a declared projection is an observation,
# not permission to omit that check. objectCallChecks currently records
# only same-unit calls on the checked by-value pair path.
PAIR_FIELDS=tuple("pair"+field for field in (
    "Records SourceFunctions SourceInputs SourceCalls SourceArguments SourceResults SourceResultFunctions "
    "LowIRFunctions LowIRInputs LowIRCalls LowIRArguments LowIRResults LowIRReturns LowIRCopies "
    "LowIRPaddedCopies LowIRFieldCopies MachineFunctions PrunedFunctions MachineEntries MachineArguments "
    "MachineCalls MachineResults MachineReturns MachineCopies").split())

def checked_pair_evidence(s):
    declared={k for k in s if k.startswith("pair")}
    if not declared:
        return s.get("objectCallChecks",0)==0
    if declared!={*PAIR_FIELDS,"pairPhysicalVerified"} or s["pairPhysicalVerified"] is not True:
        return False
    common=("functions runtimeCallChecks objectLayoutChecks objectLifetimeChecks objectCallChecks "
            "objectMemoryRegions objectFieldWrites abiCalls abiParameterChecks abiRegisterArguments "
            "machineInstructions machineFunctions machinePrunedFunctions").split()
    if any(type(s.get(k)) is not int or s[k]<0 for k in (*PAIR_FIELDS,*common)):
        return False
    if any(k in s for k in ("emptyTranslationUnit","emptyLowIR","emptyObject")):
        return False
    for phase in ("Functions","Inputs","Calls","Arguments","Results"):
        if s["pairSource"+phase]!=s["pairLowIR"+phase]:
            return False
    f,inputs,calls,args,results,returns=(s["pairSource"+k] for k in
        ("Functions","Inputs","Calls","Arguments","Results","ResultFunctions"))
    copies,padded,field=(s["pairLowIR"+k] for k in ("Copies","PaddedCopies","FieldCopies"))
    if not (0<s["pairRecords"]<=f<=min(256,s["functions"]) and s["pairRecords"]<=s["objectLayoutChecks"] and
            f<=inputs<=3*f and calls==s["objectCallChecks"]<=min(32768,s["runtimeCallChecks"],s["abiCalls"]) and
            calls<=args<=3*calls and results<=calls and (not results or returns) and
            returns==s["pairLowIRReturns"]<=f and inputs+args+results<=s["objectLifetimeChecks"] and
            inputs+args<=s["abiRegisterArguments"]<=s["abiParameterChecks"]):
        return False
    # Entry homes and returned call values are materialized with CopyObject.
    # A return can reuse its result slot. Field copies each write both words.
    if not (padded<=copies and inputs+results<=copies and field*2<=s["objectFieldWrites"] and
            inputs+args+max(results,returns)<=copies+field<=inputs+args+results+returns and
            2*(copies+field)<=s["objectMemoryRegions"]):
        return False
    if s["pairRecords"]==1 and padded not in (0,copies):
        return False
    kept,entries,passed,edges,got,sent,moves=(s["pairMachine"+k] for k in
        ("Functions","Entries","Arguments","Calls","Results","Returns","Copies"))
    pruned=s["pairPrunedFunctions"]
    # The production machine checker matches each retained owner, register
    # and relocation. Compare aggregate counts without billing a pruned body
    # as physical work. Frame MOVUPS copies exclude incoming spills.
    if not (kept+pruned==f and kept<=s["machineFunctions"] and pruned<=s["machinePrunedFunctions"] and
            kept<=entries<=3*kept and pruned<=inputs-entries<=3*pruned and
            edges<=calls and edges<=passed<=3*edges and calls-edges<=args-passed<=3*(calls-edges) and
            got<=edges and got<=results and results-got<=calls-edges and
            sent<=kept and 0<=returns-sent<=pruned and moves<=copies-inputs-results and
            2*(entries+passed+got+sent+moves)+edges<=s["machineInstructions"]):
        return False
    if not kept and (edges or moves):
        return False
    return bool(pruned) or (entries,edges,passed,got,sent)==(inputs,calls,args,results,returns)


def _pair_machine_elf(sections,symbols,read,proof):
    """Independent cross-check of owned code and actual direct call fields.

    The compiler's full MIR and decoder still own register and type proofs.
    A stripped object alone cannot reconstruct source pair identities.
    """
    from bisect import bisect_right
    if not checked_pair_evidence(proof):
        return False
    if "pairPhysicalVerified" not in proof:
        return True
    functions=set()
    ranges=[]
    for i,(_,info,_,section,start,size) in enumerate(struct.iter_unpack("<IBBHQQ",symbols)):
        if info&15!=2 or not section:
            continue
        if (section>=len(sections) or sections[section][1]!=1 or sections[section][2]&7!=6 or
                not size or start+size>sections[section][5] or len(functions)>=proof["machineFunctions"]):
            return False
        functions.add(i)
        ranges.append((section,start,start+size))
    ranges.sort()
    if (len(ranges)!=proof["machineFunctions"] or
            sum(end-start for _,start,end in ranges)!=proof["machineCodeBytes"] or
            any(a[0]==b[0] and a[2]>b[1] for a,b in zip(ranges,ranges[1:]))):
        return False
    calls=0
    sites=set()
    for _,kind,_,_,off,length,_,section,_,_ in sections:
        if kind not in (4,9) or not sections[section][2]&4:
            continue
        if kind!=4:
            return False
        for at,info,addend in struct.iter_unpack("<QQq",read(off,length)):
            # Bound x64 MIR transfers always use R_X86_64_PLT32, including
            # local targets. The bare pair ABI admits no tail transfers.
            if ((info&0xffffffff)!=4 or info>>32 not in functions or addend!=-4 or
                    (section,at) in sites or not at or at+4>sections[section][5]):
                return False
            owner=bisect_right(ranges,(section,at))-1
            if owner<0 or ranges[owner][0]!=section or ranges[owner][2]<at+4:
                return False
            inst=read(sections[section][4]+at-1,5)
            if inst[0] not in (0xe8,0xe9) or any(inst[1:]):
                return False
            calls+=inst[0]==0xe8
            sites.add((section,at))
    return (proof["pairMachineCalls"]<=calls<=len(sites)<=proof["abiCalls"] and
            (proof["machinePrunedFunctions"] or len(sites)==proof["abiCalls"]) and
            (proof["pairMachineFunctions"]!=len(functions) or proof["pairMachineCalls"]==len(sites)))



# The generated leaf contributes one ABI/LowIR function but no source
# function. These counters are optional as a unit, never scalar defaults.
INTEGRAL_FIELDS=(
    "SourceFunctions SourceInputs SourceOutputs SourceCalls SourceAggregates SourceForwarded "
    "SourceSwitches SourceCases SourceOperations SourceReturns SourceAssignments "
    "LowIRFunctions LowIRInputs LowIRRecordInputs LowIROutputs LowIRCalls LowIRArguments "
    "LowIRAggregateCalls LowIROutputCalls LowIRSwitches LowIRCases LowIRCopies LowIROutputChecks "
    "LowIRDivisions LowIRLeftShifts LowIRRightShifts LowIROperations LowIRWork LowIRBranches LowIRReturns "
    "MachineFunctions MachineAggregateEntries MachineAggregateCalls MachineWordOutputs MachinePairOutputs "
    "MachineOutputCopies MachineOutputStores MachineDivisions MachineLeftShifts MachineRightShifts "
    "MachineJumpTables MachineTableEntries MachineTablePaddingBytes MachineEntries MachineArguments "
    "MachineResults MachineReturns MachineCopies").split()
INTEGRAL_LEAF=bytes.fromhex("55 48 89 e5 48 89 37 88 57 08 5d c3")

def checked_integral_evidence(s):
    declared={k[8:] for k in s if k.startswith("integral")}
    if (declared!={*INTEGRAL_FIELDS,"PhysicalVerified"} or s["integralPhysicalVerified"] is not True or
            any(k.startswith("pair") or k in ("emptyTranslationUnit","emptyLowIR","emptyObject") for k in s)):
        return False
    common=("functions initializedFunctions sourceFunctionsChecked constantOnlyFunctions abiCalls abiFunctions "
            "abiParameterChecks abiReturnChecks abiRegisterArguments abiStackArguments abiStackArgumentBytes "
            "abiSymbolChecks machineFunctions machinePrunedFunctions machineInstructions machineCodeBytes "
            "machineBranchChecks machineRelocationChecks machineMirInstructions objectCallChecks").split()
    g={k:s["integral"+k] for k in INTEGRAL_FIELDS}
    if any(type(x) is not int or x<0 for x in [*g.values(),*(s.get(k) for k in common)]):
        return False
    unused=s.get("unusedInlineEnumFunctions",0)
    f,calls=g["SourceFunctions"],g["SourceCalls"]
    if not (type(unused) is int and unused>=0 and
            0<f<64 and s["abiCalls"]<=262144 and f+1==s["functions"]==s["initializedFunctions"]==s["abiFunctions"]==
            g["LowIRFunctions"]==g["MachineFunctions"]==s["machineFunctions"]==s["abiSymbolChecks"] and
            f+unused+s["constantOnlyFunctions"]==s["sourceFunctionsChecked"] and
            not (s["machinePrunedFunctions"] or s["abiStackArguments"] or s["abiStackArgumentBytes"]) and
            f<=g["SourceInputs"]<=6*f and g["SourceInputs"]+3==g["LowIRInputs"] and
            g["MachineAggregateEntries"]==1 and 0<g["SourceOutputs"]<=f and
            g["SourceOutputs"]+1==g["LowIROutputs"]<=g["LowIROutputChecks"]<=g["LowIRReturns"] and
            g["MachineWordOutputs"]+g["MachinePairOutputs"]==g["SourceOutputs"] and
            g["MachineOutputCopies"]+g["MachineOutputStores"]==g["SourceAssignments"]>=g["SourceOutputs"]):
        return False
    if not (0<g["SourceAggregates"]==g["LowIRAggregateCalls"]==g["MachineAggregateCalls"] and
            calls+g["SourceAggregates"]==g["LowIRCalls"]==s["abiCalls"] and
            s["machineRelocationChecks"]-s["abiCalls"] in (0,6*f+5) and
            g["SourceForwarded"]==g["LowIROutputCalls"]<=calls and
            g["LowIRCalls"]<=g["LowIRArguments"]<=6*g["LowIRCalls"] and
            g["LowIRInputs"]+g["LowIRArguments"]==s["abiParameterChecks"]==s["abiRegisterArguments"] and
            f<=g["SourceReturns"] and g["SourceReturns"]+1<=s["abiReturnChecks"]-s["abiFunctions"]-
            s["abiCalls"]<=g["LowIRReturns"] and g["LowIRBranches"]<=s["machineMirInstructions"] and
            g["SourceSwitches"]==g["LowIRSwitches"]>=g["MachineJumpTables"] and
            g["SourceCases"]==g["LowIRCases"]>=g["MachineTableEntries"] and
            g["MachineTablePaddingBytes"]<=3*g["MachineJumpTables"] and
            g["SourceOperations"]==g["LowIROperations"] and g["LowIRWork"]):
        return False
    ops=("Divisions","LeftShifts","RightShifts")
    return (all(g["LowIR"+k]==g["Machine"+k] for k in ops) and
            sum(g["Machine"+k] for k in ops)<=g["SourceOperations"] and
            0<g["LowIRRecordInputs"]==g["MachineEntries"]<=g["SourceInputs"] and
            g["MachineResults"]<=calls and g["MachineArguments"]<=g["LowIRArguments"] and
            g["MachineReturns"]<=f and g["MachineEntries"]+g["MachineResults"]+
            g["MachineCopies"]+g["MachineOutputCopies"]==g["LowIRCopies"])


def _integral_code(code,*,packed=False):
    """Walk fixed O0 Course forms. No byte search for E8 or table opcodes.

    This cross-check cannot recover MIR operands or prove source guards.
    Reject holes, jumping into data/partial instructions, non-table indirect
    transfers and table bytes counted as instructions. Positions are local
    to one aligned STT_FUNC.
    """
    at=0
    table=len(code)
    edges=[]
    ops=[]
    tables=entries=0
    def check(ok):
        if not ok:
            raise ValueError("invalid integral machine form")
    def take(n,signed=False):
        nonlocal at
        check(at+n<=table)
        at+=n
        return int.from_bytes(code[at-n:at],"little",signed=signed)
    while at<table:
        check(len(ops)<32768)
        pos=at
        op=take(1)
        half=packed and op==0x66
        if half:
            op=take(1)
        rex=op if 0x40<=op<=0x4f else 0
        if rex:
            op=take(1)
        if op==15:
            op=0xf00|take(1)
        if half:
            check(op==0x89 and rex==0x44)
        reg=base=mode=-1
        d=0
        if 0x50<=op<=0x5f or op in (0xc9,0xc3):
            pass
        elif 0xb8<=op<=0xbf:
            take(8 if rex&8 else 4)
        elif 0x70<=op<=0x7f or 0xf80<=op<=0xf8f or op in (0xeb,0xe9,0xe8):
            check(not rex)
            d=take(1 if op<=0x7f or op==0xeb else 4,True)
            if op!=0xe8:
                edges.append(at+d)
        elif packed and op==0x8d and rex==0x48 and code[at:at+1]==b"\x05":
            # A direct literal return carries one separate PC32 proof.
            check(take(1)==5 and take(4)==0)
            reg,base,mode=0,5,0
        elif op==0x8d and rex==0x4c and code[at:at+1]==b"\x1d":
            # cmpq $last, index ; ja fallback ; lea table(%rip),r11 ;
            # movslq (r11,index,4),r10 ; add r11,r10 ; jmp *r10
            check(len(ops)>=2 and ops[-1][1] in (0x77,0xf87))
            _,cmpop,cr,group,index,m,last=ops[-2]
            check(cmpop in (0x81,0x83) and cr&8 and group==7 and m==3 and
                  index not in (4,11) and 0<=last<4096-entries)
            take(1)
            addr=take(4,True)
            addr+=at
            if not tables:
                table=addr
            check(at+10<=table<=len(code) and table%4==0 and
                  addr==table+4*entries and addr+4*(last+1)<=len(code))
            check(code[at:at+10]==bytes([0x4f if index>=8 else 0x4d,0x63,0x14,0x83+8*(index&7),
                                         0x4d,0x01,0xda,0x41,0xff,0xe2]))
            at+=10
            for j in range(last+1):
                edges.append(addr+struct.unpack_from("<i",code,addr+4*j)[0])
            tables+=1
            entries+=last+1
        else:
            check(op in (1,9,0x21,0x29,0x31,0x33,0x39,0x80,0x81,0x83,0x84,0x85,0x88,0x89,
                         0x8b,0x8d,0xc7,0xd3,0xf7,0xf10,0xf11,0xfaf,0xfb6) or 0xf90<=op<=0xf9f or
                  packed and op in (0xfb7,0xc1,0xc6))
            rm=take(1)
            mode,reg,base=rm>>6,((rm>>3)&7)+2*(rex&4),(rm&7)+8*(rex&1)
            if mode!=3:
                check(mode or base&7!=5)
                if base&7==4:
                    check((base==12 or packed and base==4 and op==0x88 and rex==0x44 and
                           reg==11 and not mode) and take(1)==0x24)
                if mode:
                    d=take(1 if mode==1 else 4,True)
            if op==0xc6:
                check(reg==0 and mode in (1,2) and base==5 and not rex)
                take(1)
            if op==0xc1:
                check(rex==0x49 and mode==3 and reg==4 and base==11 and take(1)==32)
            if op in (0x80,0x81,0x83,0xc7):
                imm=take(1 if op in (0x80,0x83) else 4,True)
                if mode==3:
                    d=imm
            if op==0xf7:
                check(rex&8 and mode==3 and reg in (2,6))
                if reg==6:
                    check(len(ops)>=2 and code[ops[-1][0]:pos]==b"\x33\xd2" and base not in (0,2))
            if op==0xd3:
                check(rex&8 and mode==3 and reg in (4,5) and base!=1 and ops and
                      ops[-1][1]==0x8b and ops[-1][2]&8 and ops[-1][3]==1 and ops[-1][5]==3)
            if op in (0xf10,0xf11):
                check(reg==7 and not rex&14 and mode!=3)
        ops.append((pos,op,rex,reg,base,mode,d))
        if op==0xc3:
            break
    check(code.startswith(b"\x55\x48\x89\xe5") and ops[-1][1]==0xc3 and ops[-2][1] in (0xc9,0x5d))
    padding=table-at
    check(0<=padding<=(3 if tables else 0) and code[at:table]==b"\xcc"*padding and
          table+4*entries==len(code))
    starts={o[0] for o in ops}
    check(all(t in starts for t in edges))
    return ops,at,len(edges),tables,entries,padding


def _integral_debug(sections,labels,symbols,name_of,read,functions,helper,proof,*,extra_text=0):
    """Reconcile the line-only DWARF fixups separately from text calls.

    The source functions each have one line program, one DIE and one
    [start,end) pair. The generated constructor has no source location.
    No relocation in a non-allocatable section can discharge a code edge.
    """
    wanted={b".debug_"+k for k in (b"line",b"info",b"str",b"abbrev",b"ranges")}
    rows=list(struct.iter_unpack("<IBBHQQ",symbols))
    debug={i:key for i,key in enumerate(labels) if key.startswith(b".debug_")}
    external=proof["machineRelocationChecks"]-proof["abiCalls"]-extra_text
    if not debug:
        return not external and not any(k.startswith(b".rela.debug_") for k in labels)
    if len(debug)!=5 or set(debug.values())!=wanted:
        return False
    refs={}
    for i,key in debug.items():
        _,kind,flags,addr,off,n,link,info,align,stride=sections[i]
        if (kind,flags,addr,link,info,align,stride)!=(1,0,0,0,0,1,0) or not n:
            return False
        indices=[j for j,r in enumerate(rows) if r[3]==i]
        if len(indices)!=1 or rows[indices[0]]!=(0,3,0,i,0,0):
            return False
        refs[key]=indices[0]
    nfunc=len(functions)-int(helper is not None)
    if external!=6*nfunc+5:
        return False
    fixups={}
    for i,(_,kind,flags,addr,off,n,link,target,align,stride) in enumerate(sections):
        if kind not in (4,9) or target not in debug:
            continue
        key=debug[target]
        if (kind!=4 or flags!=0x40 or addr or labels[i]!=b".rela"+key or
                align!=8 or stride!=24 or n>external*24 or key in fixups):
            return False
        found=fixups[key]=[]
        last=0
        for pos,binding,addend in struct.iter_unpack("<QQq",read(off,n)):
            symbol,code=binding>>32,binding&0xffffffff
            width=8 if code==1 else 4
            if (code not in (1,10) or pos<last or pos+width>sections[target][5] or
                    any(read(sections[target][4]+pos,width))):
                return False
            last=pos+width
            found.append((pos,symbol,code,addend))
    if set(fixups)!={b".debug_line",b".debug_info",b".debug_ranges"}:
        return False
    line,info,ranges=(fixups[b".debug_"+k] for k in (b"line",b"info",b"ranges"))
    order=[j for _,j,_,_ in line]
    if (len(order)!=nfunc or set(order)!=set(functions)-{helper} or
            len(info)!=3*nfunc+5 or len(ranges)!=2*nfunc or
            any((k,a)!=(1,0) for _,_,k,a in line)):
        return False
    for row,(pos,label) in zip(info,[(6,b"abbrev"),(12,b"str"),(16,b"str"),(22,b"line"),(26,b"ranges")]):
        if row[:3]!=(pos,refs[b".debug_"+label],10) or (label!=b"str" and row[3]):
            return False
    def data(key):
        return read(*sections[rows[refs[b".debug_"+key]][3]][4:6])
    strings=data(b"str")
    # LineEncoder appends the CU file, producer and one symbol per DIE.
    # A relocation into the middle of a string is not the same reference.
    producer=b"cppgm\0"
    producer_start=strings.find(b"\0")+1
    if (producer_start<=1 or info[1][3]!=0 or info[2][3]!=producer_start or
            not strings.startswith(producer,producer_start) or
            data(b"ranges")!=bytes((nfunc+1)*16)):
        return False
    cursor=producer_start+len(producer)
    desc=data(b"info")
    for i,j in enumerate(order):
        width=rows[j][5]
        name=name_of(rows[j][0])+b"\0"
        a,b,c=info[5+3*i:8+3*i]
        if (a[1:3]!=(refs[b".debug_str"],10) or a[3]!=cursor or not strings.startswith(name,cursor) or
                b!=(a[0]+4,*a[1:]) or c!=(a[0]+8,j,1,0) or
                desc[c[0]+8:c[0]+16]!=struct.pack("<Q",width) or
                ranges[2*i:2*i+2]!=[(16*i,j,1,0),(16*i+8,j,1,width)]):
            return False
        cursor+=len(name)
    return cursor==len(strings)


def _integral_machine_elf(sections,labels,symbols,name_of,read,s):
    """Check physical symbols, call fixups and measured effects in the file."""
    ranges={}
    names=set()
    functions={}
    helper=None
    for index,(name,info,other,sec,start,n) in enumerate(struct.iter_unpack("<IBBHQQ",symbols)):
        is_code=0<sec<len(sections) and sections[sec][2]&4
        if info&15!=2 and not is_code:
            continue
        key=name_of(name)
        if (not is_code or info not in (2,0x12) or other or not key or key in names or
                sections[sec][1:3]!=(1,6) or start%16 or n<6 or n>1<<20 or
                start+n>sections[sec][5] or len(names)>=64):
            return False
        names.add(key)
        ranges.setdefault(sec,[]).append((start,start+n))
        code=read(sections[sec][4]+start,n)
        if key.startswith(b"@") or code==INTEGRAL_LEAF:
            if info!=2 or not key.startswith(b"@") or code!=INTEGRAL_LEAF or helper is not None:
                return False
            helper=index
        functions[index]=(sec,start,_integral_code(code))
    if helper is None or len(functions)!=s["machineFunctions"]:
        return False
    if not _integral_debug(sections,labels,symbols,name_of,read,functions,helper,s):
        return False
    relocations={}
    for sec,(_,kind,flags,_,off,n,_,target,_,_) in enumerate(sections):
        if flags&4:
            if sec not in ranges:
                return False
            prev=0
            for a,b in sorted(ranges[sec]):
                if not 0<=a-prev<16 or read(off+prev,a-prev)!=b"\xcc"*(a-prev):
                    return False
                prev=b
            if prev!=n:
                return False
        if kind in (4,9):
            if labels[target].startswith(b".debug_"):
                continue
            if kind!=4 or target not in ranges or n>24*s["abiCalls"]:
                return False
            for loc,info,addend in struct.iter_unpack("<QQq",read(off,n)):
                if ((info&0xffffffff)!=4 or info>>32 not in functions or addend!=-4 or
                        (target,loc) in relocations):
                    return False
                relocations[(target,loc)]=info>>32
    if len(relocations)!=s["abiCalls"]:
        return False
    def pair(ops,j,op,regs):
        if j<0 or j+2>len(ops):
            return False
        d=ops[j][6]
        return (d<=-16 and d%8==0 and
                all(x[1]==op and x[2]&8 and x[3]==reg and x[4]==5 and
                    x[5] in (1,2) and x[6]==d+8*k for k,(x,reg) in enumerate(zip(ops[j:j+2],regs))))
    counts={k:0 for k in INTEGRAL_FIELDS if k.startswith("Machine")}
    counts.update(MachineFunctions=len(functions),MachineAggregateEntries=1)
    instructions=code_bytes=branches=0
    calls=[]
    targets={}
    for index,(sec,base,(ops,n,edges,tables,entries,pad)) in functions.items():
        instructions+=len(ops)+3*tables
        code_bytes+=n
        branches+=edges
        counts["MachineJumpTables"]+=tables
        counts["MachineTableEntries"]+=entries
        counts["MachineTablePaddingBytes"]+=pad
        j=2
        if ops[j][1] in (0x81,0x83) and ops[j][3:6]==(5,4,3):
            j+=1
        saves=[]
        while j<len(ops) and 0x50<=ops[j][1]<=0x57:
            saves.append((ops[j][1]&7)+8*(ops[j][2]&1))
            j+=1
        stop=len(ops)-2
        for reg in saves:
            stop-=1
            if stop<j or ops[stop][1]!=0x58+(reg&7) or 8*(ops[stop][2]&1)!=reg&8:
                return False
        if j>=stop or sorted(set(saves),reverse=True)!=saves:
            return False
        result=pair(ops,stop-2,0x8b,(0,2))
        counts["MachineReturns"]+=result
        if ops[j][1]==0x8b and ops[j][3] in saves and ops[j][4:6]==(7,3):
            j+=1
        pairs=[]
        for regs in ((7,6),(6,2),(1,8)):
            if pair(ops,j,0x89,regs):
                pairs.append(regs)
                j+=2
        counts["MachineEntries"]+=len(pairs)
        output=None
        copies=stores=0
        for j,(pos,op,rex,reg,rm,mode,d) in enumerate(ops):
            if op==0xe8:
                callee=relocations.pop((sec,base+pos+1),None)
                if callee is None or d:
                    return False
                calls.append((index,j,callee))
                branches+=1
            if op==0xf7 and reg==6:
                counts["MachineDivisions"]+=1
            if op==0xd3:
                counts["MachineLeftShifts" if reg==4 else "MachineRightShifts"]+=1
            if op==0xf10:
                if j+1==len(ops) or ops[j+1][1]!=0xf11:
                    return False
            if op==0xf11:
                if not j or ops[j-1][1]!=0xf10:
                    return False
                if rm==5:
                    if ops[j-1][4]!=5 or d%8 or abs(d-ops[j-1][6])<16:
                        return False
                    counts["MachineCopies"]+=1
                    continue
                copies+=1
            elif op in (0x88,0x89,0xc7) and rm!=5 and mode!=3 and index!=helper:
                if not rex&8 or op==0x88:
                    return False
                stores+=1
            else:
                continue
            if rm not in saves or d or output not in (None,rm):
                return False
            output=rm
        counts["MachineOutputCopies"]+=copies
        counts["MachineOutputStores"]+=stores
        counts["MachinePairOutputs"]+=bool(copies)
        counts["MachineWordOutputs"]+=bool(stores and not copies)
        targets[index]=(pairs,result,output is not None)
    forwarded=0
    for owner,j,callee in calls:
        ops=functions[owner][2][0]
        pairs,result,output=targets[callee]
        counts["MachineAggregateCalls"]+=callee==helper
        forwarded+=output
        if output and not targets[owner][2]:
            return False
        for k,regs in enumerate(reversed(pairs)):
            if not pair(ops,j-output-2*(k+1),0x8b,regs):
                return False
            counts["MachineArguments"]+=1
        if result:
            if not pair(ops,j+1,0x89,(0,2)):
                return False
            counts["MachineResults"]+=1
    return (not relocations and forwarded==s["integralLowIROutputCalls"] and
            instructions==s["machineInstructions"] and code_bytes==s["machineCodeBytes"] and
            branches==s["machineBranchChecks"] and all(s["integral"+k]==v for k,v in counts.items()))


# Generated helper: receive a pointer, five register bytes and the sixth
# stack byte. The only stores through the receiver cover offsets 0..5.
BYTE_UNIT_LEAF=bytes.fromhex(
    "55 48 89 e5 48 83 ec 10 0f b6 45 10 88 45 f8 40 88 37 88 57 01 88 4f "
    "02 44 88 47 03 44 88 4f 04 44 0f b6 5d f8 44 88 5f 05 c9 c3")
BYTE_UNIT_FIELDS=(
    "SourceFunctions SourceInputs SourceCalls SourceAggregates SourceLiterals SourceReturns SourceSwitches SourceCases "
    "LowIRFunctions LowIRInputs LowIRCalls LowIRArguments LowIRAggregateCalls LowIRRecordCalls LowIRCopies "
    "LowIRReturns LowIRSwitches LowIRCases LowIRBranches LowIRLiterals LowIRLiteralBytes LowIRFieldReads LowIRFieldWrites "
    "MachineFunctions MachineCalls MachineGroups MachineLiterals MachineLiteralBytes").split()


def _checked_byte_evidence(s):
    # The byte-unit ledger owns the literal pool as well as the local
    # unsigned words. The machine reader reconciles every pool byte.
    if not s.get("privateUnsigned") or "privateUnsignedVerified" not in s:
        return False
    fields={k[8:] for k in s if k.startswith("byteUnit")}
    if (fields!={*BYTE_UNIT_FIELDS,"PhysicalVerified","Functions","Literals","References"} or
            s["byteUnitPhysicalVerified"] is not True or not checked_pair_evidence(s) or any(k.startswith(("integral","pair")) or
            k in ("emptyTranslationUnit","emptyLowIR","emptyObject","inlineConstants","inlineExtents","inlineTags","privateMasks",
                  "orderingBytes","constantObjectBodies","booleanMembers")
            for k in s)):
        return False
    common=("functions initializedFunctions sourceFunctionsChecked constantOnlyFunctions abiCalls abiFunctions "
            "abiParameterChecks abiReturnChecks abiRegisterArguments abiStackArguments abiStackArgumentBytes "
            "abiSymbolChecks machineFunctions machinePrunedFunctions machineInstructions machineCodeBytes "
            "machineBranchChecks machineRelocationChecks machineMirInstructions objectCallChecks").split()
    g={k:s["byteUnit"+k] for k in BYTE_UNIT_FIELDS}
    if any(type(x) is not int or x<0 for x in [*g.values(),*(s.get(k) for k in common)]):
        return False
    unused=s.get("unusedInlineEnumFunctions",0)
    f=g["SourceFunctions"]
    c=g["LowIRCalls"]
    r=g["LowIRLiterals"]
    a=g["SourceAggregates"]
    if not (type(unused) is int and unused>=0 and 0<f<64 and
            f+1==g["LowIRFunctions"]==g["MachineFunctions"]==s["functions"]==s["initializedFunctions"]==
            s["abiFunctions"]==s["abiSymbolChecks"]==s["machineFunctions"] and not s["machinePrunedFunctions"] and
            s["sourceFunctionsChecked"]==f+s["constantOnlyFunctions"]+unused and
            f<=g["SourceInputs"]<=6*f and g["SourceInputs"]+7==g["LowIRInputs"] and
            0<a==g["LowIRAggregateCalls"] and c==g["SourceCalls"]+a==s["abiCalls"]==g["MachineCalls"] and
            c+6*a<=g["LowIRArguments"]<=6*c+a and g["LowIRInputs"]+g["LowIRArguments"]==
            s["abiParameterChecks"]==s["abiStackArguments"]+s["abiRegisterArguments"] and
            s["abiStackArguments"]==a+1 and s["abiStackArgumentBytes"]==8*(a+1) and
            f<=g["SourceReturns"] and g["SourceReturns"]+1<=s["abiReturnChecks"]-c-f-1<=g["LowIRReturns"] and
            g["SourceSwitches"]==g["LowIRSwitches"]<=g["SourceCases"]==g["LowIRCases"] and
            g["LowIRBranches"]<=s["machineMirInstructions"] and
            0<g["LowIRRecordCalls"]==g["LowIRCopies"]<=g["LowIRFieldReads"] and
            g["LowIRFieldWrites"]==6 and 0<g["MachineGroups"]<=f and
            0<g["SourceLiterals"]==r==g["MachineLiterals"] and
            2*r<=g["MachineLiteralBytes"]==g["LowIRLiteralBytes"]<=65536 and
            c+r<=32768 and s["machineRelocationChecks"]-c-r in (0,6*f+5)):
        return False
    functions,literals,refs=(s["byteUnit"+k] for k in ("Functions","Literals","References"))
    return (all(isinstance(x,list) for x in (functions,literals,refs)) and
            len(functions)==f+1 and 0<len(literals)<=r and len(refs)==c+r)


def _byte_ledger(s,*,parser=False):
    prefix="parserUnit" if parser else "byteUnit"
    function_keys={"name","binding","hex","role"} if parser else {"name","binding","hex"}
    def name(key):
        if not isinstance(key,str) or not key or "\0" in key or len(key)>1024:
            raise ValueError("invalid machine symbol")
        result=key.encode("utf-8")
        if len(result)>1024:
            raise ValueError("long machine symbol")
        return result
    def payload(row,limit):
        text=row["hex"]
        if (not isinstance(text,str) or not 0<len(text)<=2*limit or len(text)%2 or
                not re.fullmatch("[a-f0-9]+",text)):
            raise ValueError("invalid byte ledger")
        return bytes.fromhex(text)
    names={}
    for row in s[prefix+"Functions"]:
        if (not isinstance(row,dict) or set(row)!=function_keys or
                type(row["binding"]) is not int or row["binding"] not in (0,1,2)):
            raise ValueError("invalid byte function")
        key=name(row["name"])
        if key in names:
            raise ValueError("duplicate byte function")
        names[key]=(2+16*row["binding"],payload(row,1<<20))
    for row in s[prefix+"Literals"]:
        if not isinstance(row,dict) or set(row)!={"name","hex"}:
            raise ValueError("invalid byte literal")
        key=name(row["name"])
        raw=payload(row,4097)
        if key in names or (not parser and len(raw)<2) or raw[-1] or b"\0" in raw[:-1]:
            raise ValueError("duplicate or unterminated byte literal")
        names[key]=(1,raw)
    sites={}
    for row in s[prefix+"References"]:
        if (not isinstance(row,dict) or set(row)!={"owner","offset","target","type"} or
                type(row["type"]) is not int or row["type"] not in (2,4) or
                type(row["offset"]) is not int or not 0<row["offset"]<1<<20):
            raise ValueError("invalid byte relocation")
        site=(name(row["owner"]),row["offset"])
        if site in sites:
            raise ValueError("duplicate byte relocation")
        sites[site]=(name(row["target"]),row["type"])
    return names,sites


def _byte_sections(sections,labels,read,proof,tab,strings,shstr,*,parser=False):
    """Admit one writer dialect. Groups belong to a specific weak body
    and must contain its relocation section whenever that section exists.
    """
    groups={}
    reloc={}
    texts=set()
    pool=stack=None
    for i,(_,kind,flags,addr,off,n,link,info,align,ent) in enumerate(sections):
        if i==0:
            continue
        label=labels[i]
        if addr or not align or off%align:
            raise ValueError("invalid byte section layout")
        if i==tab:
            if label!=b".symtab" or flags or align!=8:
                raise ValueError("invalid byte symbol table")
        elif i in (strings,shstr):
            if (label!=(b".strtab" if i==strings else b".shstrtab") or
                    (kind,flags,link,info,align,ent)!=(3,0,0,0,1,0)):
                raise ValueError("invalid byte strings")
        elif label==b".note.GNU-stack":
            if stack or (kind,flags,n,link,info,align,ent)!=(1,0,0,0,0,1,0):
                raise ValueError("invalid stack note")
            stack=i
        elif parser and label==b".rodata" and flags==0x202:
            if (kind,n,link,info,align,ent)!=(1,1,0,0,1,0):
                raise ValueError("invalid grouped parser constant")
        elif label==b".rodata":
            if pool or (kind,flags,link,info,align,ent)!=(1,2,0,0,4,0) or not n:
                raise ValueError("invalid byte constant pool")
            pool=i
        elif label==b".text":
            if (kind,link,info,align,ent)!=(1,0,0,16,0) or flags not in (6,0x206) or not n:
                raise ValueError("invalid byte text")
            texts.add(i)
        elif label==b".group":
            if ((kind,flags,link,align,ent)!=(17,0,tab,4,4) or n not in (8,12) or
                    not info or info in groups):
                raise ValueError("invalid byte group")
            groups[info]=struct.unpack("<"+"I"*(n//4),read(off,n))
        elif label in (b".rela.text",b".rela.debug_line",b".rela.debug_info",b".rela.debug_ranges"):
            if (kind!=4 or link!=tab or not 0<info<len(sections) or label!=b".rela"+labels[info] or
                    align!=8 or ent!=24 or not n or n%24 or n>24*proof["machineRelocationChecks"] or
                    flags!=(0x40|(sections[info][2]&0x200))):
                raise ValueError("invalid byte relocation section")
            if label==b".rela.text":
                if info in reloc:
                    raise ValueError("multiple relocation sections for text")
                reloc[info]=i
        elif label not in (b".debug_line",b".debug_info",b".debug_str",b".debug_abbrev",b".debug_ranges"):
            raise ValueError("unexpected byte object section")
    weak=(5 if proof["parserUnitRole"]=="parser" else 0) if parser else proof["byteUnitMachineGroups"]
    if (not stack or not pool or len(groups)!=weak+(6 if parser else 0) or
            len(texts)!=weak+1 or not reloc.keys()<=texts):
        raise ValueError("missing byte sections")
    return groups,reloc,texts,pool


def _byte_packing(raw,ops):
    # A single load of an eightbyte from the six-byte local crosses its
    # lifetime extent. Require 4+2 bytes from that same frame object.
    for j in range(3,len(ops)):
        pos,op,rex,reg,base,mode,d=ops[j]
        if (op,rex,reg,base,mode)!=(9,0x4c,11,0,3):
            continue
        low,high,shift=ops[j-3:j]
        if (low[1:6]==(0x8b,0,0,5,1) and -128<=low[6]<=-6 and
                high[1:6]==(0xfb7,0x44,11,5,1) and high[6]==low[6]+4 and
                raw[shift[0]:pos]==b"\x49\xc1\xe3\x20" and
                all(0x58<=o[1]<=0x5f or o[1] in (0xc9,0xc3) for o in ops[j+1:])):
            return True
    return False


def _byte_materialized(raw,ops,j):
    # The call result is already a register. Its spill is a full word,
    # but the copy into the C++ object must write only 4+2 owned bytes.
    if len(ops)-j<=5:
        return False
    save,low,put,high,tail=ops[j+1:j+6]
    return (save[1:6]==(0x89,0x48,0,5,1) and low[1:6]==(0x8b,0x44,11,5,1) and
            put[1:6]==(0x89,0x44,11,5,1) and high[1:6]==(0xfb7,0x44,11,5,1) and
            tail[1:6]==(0x89,0x44,11,5,1) and raw[tail[0]]==0x66 and raw[put[0]]!=0x66 and
            save[6]==low[6]==high[6]-4 and put[6]==tail[6]-4 and save[6]<=-8 and put[6]<=-6 and
            (save[6]+8<=put[6] or put[6]+6<=save[6]))


def _byte_code_sites(functions):
    sites={}
    instructions=code_bytes=branches=0
    for index,(sec,start,key,raw) in functions.items():
        ops,n,edges,tables,_,_=_integral_code(raw,packed=True)
        instructions+=len(ops)+3*tables
        code_bytes+=n
        branches+=edges
        for j,(pos,op,rex,reg,base,mode,d) in enumerate(ops):
            if op==0xe8:
                if d:
                    raise ValueError("non-relocated byte call")
                sites[(sec,start+pos+1)]=(index,key,pos+1,4,j,ops)
                branches+=1
            elif op==0x8d and (rex,reg,base,mode)==(0x48,0,5,0):
                after=ops[j+1]
                if not (j+1==len(ops)-2 or after[1] in (0xe9,0xeb) and
                        ops[j+2][0]+after[6]==ops[-2][0]):
                    raise ValueError("not a direct literal return")
                sites[(sec,start+pos+3)]=(index,key,pos+3,2,j,ops)
    return sites,instructions,code_bytes,branches


def _byte_machine_elf(sections,labels,symbols,name_of,read,s,wanted,tab,first,strings,shstr):
    names,references=_byte_ledger(s)
    if (not wanted or names.keys()&wanted.keys() or len(symbols)//24>len(names)+len(wanted)+6 or
            any(width!=4 or not local or tag for width,_,local,tag in wanted.values())):
        return False
    groups,reloc,texts,pool=_byte_sections(sections,labels,read,s,tab,strings,shstr)
    functions={}
    literals={}
    seen=set()
    spans={i:[] for i in [pool,*texts]}
    helper=None
    for index,(name,info,other,section,addr,n) in enumerate(struct.iter_unpack("<IBBHQQ",symbols)):
        if not index:
            continue
        if not 0<section<len(sections) or other or (index<first)!=(info>>4==0):
            return False
        if labels[section].startswith(b".debug_"):
            if (name,info,addr,n)!=(0,3,0,0):
                return False
            continue
        key=name_of(name)
        if key in seen or not key or not n or addr+n>sections[section][5]:
            return False
        seen.add(key)
        if key in wanted:
            expected=(1,wanted[key][1].to_bytes(4,"little"))
            if addr%4:
                return False
        elif key in names:
            expected=names[key]
        else:
            return False
        if (info!=expected[0] or len(expected[1])!=n or section not in spans or
                read(sections[section][4]+addr,n)!=expected[1]):
            return False
        spans[section].append((addr,addr+n))
        if section==pool:
            if info!=1:
                return False
            if key in names:
                literals[index]=(key,n)
            continue
        if info not in (2,0x12,0x22) or addr%16 or n<6:
            return False
        raw=expected[1]
        if info==2:
            if helper is not None or raw!=BYTE_UNIT_LEAF:
                return False
            helper=index
        elif raw==BYTE_UNIT_LEAF:
            return False
        if info==0x22:
            members=(1,section,reloc[section]) if section in reloc else (1,section)
            if (sections[section][2]!=0x206 or addr or n!=sections[section][5] or
                    groups.pop(index,None)!=members):
                return False
        elif sections[section][2]!=6:
            return False
        functions[index]=(section,addr,key,raw)
    if groups or helper is None or seen!=names.keys()|wanted.keys():
        return False
    for section,parts in spans.items():
        base,end=sections[section][4:6]
        previous=0
        for start,stop in sorted(parts):
            if not 0<=start-previous<(1 if section==pool else 16):
                return False
            if start!=previous and read(base+previous,start-previous)!=b"\xcc"*(start-previous):
                return False
            previous=stop
        if not parts or previous!=end:
            return False
    if not _integral_debug(sections,labels,symbols,name_of,read,functions,helper,s,
                           extra_text=s["byteUnitMachineLiterals"]):
        return False
    sites,n,code,branches=_byte_code_sites(functions)
    if (n!=s["machineInstructions"] or code!=s["machineCodeBytes"] or
            branches!=s["machineBranchChecks"] or len(sites)!=len(references)):
        return False
    used=set()
    aggregates=set()
    calls=[]
    generated=literal_bytes=0
    for section,table in reloc.items():
        previous=0
        for at,binding,addend in struct.iter_unpack("<QQq",read(*sections[table][4:6])):
            if addend!=-4 or at<previous or (section,at) not in sites:
                return False
            previous=at+4
            target,kind=binding>>32,binding&0xffffffff
            caller,key,offset,expected,j,ops=sites.pop((section,at))
            if kind!=expected:
                return False
            if kind==2:
                if target not in literals:
                    return False
                name,width=literals[target]
                used.add(target)
                literal_bytes+=width
            else:
                if target not in functions or caller==target:
                    return False
                name=functions[target][2]
                calls.append((caller,target,j,ops))
                if target==helper:
                    raw=functions[caller][3]
                    if (raw[offset-5:offset-1]!=b"\x44\x88\x1c\x24" or
                            raw[offset+4:offset+8]!=b"\x48\x83\xc4\x10"):
                        return False
                    generated+=1
                    aggregates.add(caller)
                    if not _byte_packing(raw,ops):
                        return False
            if references.pop((key,offset),None)!=(name,kind):
                return False
    copied=0
    for caller,target,j,ops in calls:
        if target in aggregates:
            if not _byte_materialized(functions[caller][3],ops,j):
                return False
            copied+=1
    return (not sites and not references and used==set(literals) and len(calls)==s["abiCalls"] and
            generated==s["byteUnitSourceAggregates"] and copied==s["byteUnitLowIRCopies"] and
            literal_bytes==s["byteUnitMachineLiteralBytes"])


# A parser proof describes one bounded predicate, the controlling tests and
# the ordinal -> spelling map. It must explain the actual machine code, even
# if a function's reported hex and the copy in .text are changed together.
_PARSER_NA=(1<<32)-1
_PARSER_VALUES="HeapOffset SizeOffset LocalOffset VendorStart Separator LinuxResult".split()


def _checked_parser_evidence(s):
    keys=set(("PhysicalVerified Role External Functions Literals References Tests Spelling").split()+_PARSER_VALUES)
    if ({k[10:] for k in s if k.startswith("parserUnit")}!=keys or
            s["parserUnitPhysicalVerified"] is not True or not checked_pair_evidence(s) or
            s["parserUnitRole"] not in ("parser","caller") or
            any(k.startswith(("integral","pair","byteUnit")) or
                k in ("emptyTranslationUnit","emptyLowIR","emptyObject","inlineConstants",
                      "inlineExtents","inlineTags","privateMasks") for k in s)):
        return False
    common=("functions initializedFunctions sourceFunctionsChecked constantOnlyFunctions abiCalls abiFunctions "
            "abiParameterChecks abiReturnChecks abiRegisterArguments abiStackArguments abiStackArgumentBytes "
            "abiSymbolChecks abiMangledSymbols abiCLinkageSymbols machineFunctions machinePrunedFunctions "
            "machineInstructions machineCodeBytes machineBranchChecks machineRelocationChecks "
            "machineSectionChecks machineSymbolChecks machineMirInstructions objectCallChecks").split()
    values=[s["parserUnit"+key] for key in _PARSER_VALUES]
    if any(type(x) is not int or not 0<=x<=_PARSER_NA
           for x in [*values,*(s.get(k) for k in common),s.get("unusedInlineEnumFunctions",0)]):
        return False
    caller=s["parserUnitRole"]=="caller"
    # An emitted reader cannot simultaneously be reported as absent.
    # Require the selected dormant families even if every key was removed.
    if not (s.get("dormantStringFunctions")== (150 if caller else 148) and
            s.get("dormantTextFunctions")== (3 if caller else 2) and
            checked_string_declarations(s) and checked_text_queries(s) and
            type(s.get("runtimeFunctionChecks")) is int and s["runtimeFunctionChecks"]==s["functions"] and
            type(s.get("runtimeCallChecks")) is int and s["runtimeCallChecks"]==s["abiCalls"] and
            s["objectCallChecks"]==0 and s.get("dormantTextBridges")==2 and
            s.get("dormantTextRelays")== (2 if caller else 0) and "dormantAdapterFunctions" not in s):
        return False
    f=1 if caller else 7
    functions,literals,refs,tests,spell=(s["parserUnit"+k] for k in
                                         ("Functions","Literals","References","Tests","Spelling"))
    ext=s["parserUnitExternal"]
    if not (all(type(x) is list for x in (functions,literals,refs,tests,spell)) and
            type(ext) is str and "\0" not in ext and len(ext.encode())<=1024 and bool(ext)==caller and
            s["privateUnsignedVerified"]>0 and s["orderingBytesVerified"]==4 and
            s["booleanMembersVerified"]==2 and not s["emptyStorageLifetimes"] and
            len(functions)==f==s["functions"]==s["initializedFunctions"]==s["machineFunctions"]==
            s["abiFunctions"]==s["abiSymbolChecks"]==s["abiMangledSymbols"] and not s["abiCLinkageSymbols"] and
            not s["machinePrunedFunctions"] and s["machineMirInstructions"]>0 and
            s["sourceFunctionsChecked"]==f+s["constantOnlyFunctions"]+s.get("unusedInlineEnumFunctions",0) and
            s["abiStackArguments"]==s["abiStackArgumentBytes"]==0 and
            s["abiRegisterArguments"]==s["abiParameterChecks"] and
            0<s["abiCalls"]<=len(refs)<=1024 and s["machineRelocationChecks"]-len(refs) in (0,6*f+5)):
        return False
    if caller:
        return (all(x==_PARSER_NA for x in values) and not tests and not spell and not literals and
                s["abiCalls"]==len(refs)==1 and s["abiParameterChecks"]==4 and s["abiReturnChecks"]==3)
    if not (1<=len(tests)<=256 and 2<=len(spell)<=65 and 0<len(literals)<=len(tests)+len(spell)):
        return False
    heap,size,local,start,sep,linux=values
    # The selected LP64 storage record starts with pointer, length, capacity
    # and limit words, followed by a validity flag and its empty character.
    word=struct.calcsize("<Q")
    if not ((heap,size,local)==(0,word,4*word+1) and
            0<start<4096 and sep<128 and linux<len(spell)-1):
        return False
    # Seven entry signatures, a string view at each of two accessor pairs,
    # one five-argument matcher per test and a unary call per enum lookup.
    calls=s["abiCalls"]
    lookups=calls-4-len(tests)
    return (0<=lookups<=len(tests) and s["abiParameterChecks"]==12+4+len(tests)*5+lookups and
            len(refs)==calls+len(spell)+len(tests)-lookups)


def _parser_plan(s,names):
    """Validate the ordered source occurrences before matching control flow."""
    roles={"forward":1} if s["parserUnitRole"]=="caller" else {
        "parse":1,"match":0,"size":2,"data":2,"raw-size":2,"raw-data":2,"spelling":2}
    owners={}
    for row in s["parserUnitFunctions"]:
        role=row["role"]
        if roles.pop(role,None)!=row["binding"]:
            raise ValueError("mismatched function role")
        owners[role]=row["name"].encode()
    if roles:
        raise ValueError("missing function role")
    phases=[[] for _ in range(7)]
    if "forward" in owners:
        owners["external"]=s["parserUnitExternal"].encode()
        return owners,phases
    words={k.decode():raw[:-1] for k,(kind,raw) in names.items() if kind==1}
    spell=s["parserUnitSpelling"]
    if (any(not words[k] for k in spell[:-1]) or words[spell[-1]] or any(len(v)>=4096 for v in words.values()) or
            sum(len(v)+1 for v in words.values())>1<<20):
        raise ValueError("invalid spelling table")
    keys={"phase","offsetMode","word","enumValue","exact","groupEnd","result","prefixLength"}
    previous=0
    for row in s["parserUnitTests"]:
        if (type(row) is not dict or row.keys()!=keys or type(row["word"]) is not str or
                any(type(row[k]) is not bool for k in ("exact","groupEnd")) or
                any(type(row[k]) is not int or not 0<=row[k]<=_PARSER_NA
                    for k in ("phase","offsetMode","enumValue","result","prefixLength"))):
            raise ValueError("invalid match occurrence")
        p=row["phase"]
        word,enum=row["word"],row["enumValue"]
        if (not previous<=p<=6 or row["offsetMode"]!=(0,1,0,0,0,2,2)[p] or
                (word and (not words[word] or enum!=_PARSER_NA)) or
                (not word and (p!=2 or enum>=len(spell)-1 or row["result"]!=enum or not row["exact"])) or
                (p not in (2,6) and row["exact"]!=(p in (1,3))) or
                (row["result"]>=len(spell)-1 if p in (1,2) else row["result"]!=_PARSER_NA) or
                row["prefixLength"]!=(len(words[word]) if p==0 else 0)):
            raise ValueError("invalid parser phase")
        previous=p
        phases[p].append(row)
    if (not all(phases) or len(phases[0])!=2 or any(len(phases[i])!=1 for i in (3,4,5)) or
            [r["exact"] for r in phases[6]]!=[True,False] or sum(r["groupEnd"] for r in phases[2])>64 or
            s["parserUnitVendorStart"]!=len(words[phases[4][0]["word"]])):
        raise ValueError("incomplete parser plan")
    for p,rows in enumerate(phases):
        if not rows[-1]["groupEnd"] or (p!=2 and any(r["groupEnd"] for r in rows[:-1])):
            raise ValueError("incomplete parser group")
        for a,b in zip(rows,rows[1:]):
            if not a["groupEnd"] and a["result"]!=b["result"]:
                raise ValueError("inconsistent parser result")
    # Each boundary, call and MIR Ret contributes one ABI return check.
    # The lowering may share return sites, but cannot invent new ones.
    n=s["abiReturnChecks"]-s["functions"]-s["abiCalls"]
    if not 7<=n<=13+len(spell)+sum(int(row["groupEnd"]) for row in phases[2]):
        raise ValueError("parser return count")
    return owners,phases


class _ParserCode:
    """Read a single frame-pointer SysV function, with labels at op boundaries.

    The accepted instructions are an inverse of the bounded x64 lowering,
    including its argument registers and exact-width loads and stores.
    Branch widths and addresses are decoded, not compared to a snapshot.
    """
    def __init__(self,raw,role,owners,sites):
        self.raw=raw
        self.owner=owners[role]
        self.owners=owners
        self.sites=sites
        self.end=len(raw)
        self.pos=self.count=self.branches=0
        self.labels={}
        self.edges=[]

    def consume(self,n):
        at=self.pos
        self.pos+=n
        if self.pos>self.end:
            raise ValueError("truncated parser instruction")
        return self.raw[at:self.pos]

    def op(self,*ops):
        for op in ops:
            b=bytes.fromhex(op) if isinstance(op,str) else op
            if self.consume(len(b))!=b:
                raise ValueError("unexpected parser operation")
            self.count+=1

    def label(self,key):
        if key in self.labels:
            raise ValueError("duplicate block")
        self.labels[key]=self.pos

    def jump(self,cond,key):
        # Short or near Jcc, and short or near direct JMP.
        code={None:None,"ae":3,"e":4,"ne":5,"be":6,"a":7}[cond]
        short=bytes([0xeb if code is None else 0x70+code])
        near=b"\xe9" if code is None else bytes([0x0f,0x80+code])
        small=self.raw.startswith(short,self.pos)
        self.op(short if small else near)
        delta=int.from_bytes(self.consume(1 if small else 4),"little",signed=True)
        self.edges.append((key,self.pos+delta))
        self.branches+=1

    def call(self,role):
        self.op("e8")
        self.sites[self.owner,self.pos]=(self.owners[role],4)
        if any(self.consume(4)):
            raise ValueError("nonzero call displacement")
        self.branches+=1

    def literal(self,key,*,result=False):
        self.op("488d05" if result else "488d0d")  # LEA rel32 -> RAX or RCX
        self.sites[self.owner,self.pos]=(key.encode(),2)
        if any(self.consume(4)):
            raise ValueError("nonzero literal displacement")

    def compare(self,rex,operand,n):
        short=n<128
        self.op(bytes([rex,0x83 if short else 0x81])+bytes.fromhex(operand)+
                n.to_bytes(1 if short else 4,"little"))

    def field(self,opcode,modrm,offset,tail=b""):
        # Memory operand [RDI + offset] with no index.
        n=0 if not offset else 1 if offset<128 else 4
        mode={0:0,1:64,4:128}[n]
        self.op(bytes.fromhex(opcode)+bytes([mode|modrm])+offset.to_bytes(n,"little")+tail)

    def matcher(self):
        self.op("4883ec10","4839f2")  # start <= size before subtraction
        self.jump("be","init")
        self.op("33c0")
        self.jump(None,"return")
        self.label("init")
        self.op("48c745f800000000")
        self.label("key")
        self.op("4c8b4df8","4e0fbe0c09","4585c9")  # key[i] != 0
        self.jump("e","end")
        self.op("4c8b4df8","488bc6","4829d0","4939c1")  # i == size-start
        self.jump("e","miss")
        self.op("4c8bca","4c034df8","4e0fbe0c0f","488b45f8","480fbe0401","4139c1")
        self.jump("e","advance")
        self.label("miss")
        self.op("33c0")
        self.jump(None,"return")
        self.label("advance")
        self.op("4c8b4df8","49ffc1","4c894df8")
        self.jump(None,"key")
        self.label("end")
        self.op("4584c0")
        self.jump("e","prefix")
        self.op("4c8b45f8","4c8bce","4929d1","4d39c8","410f94c0","450fb6c0","4c8945f0")
        self.jump(None,"out")
        self.label("prefix")
        self.op("48c745f001000000")
        self.label("out")
        self.op("4c8b45f0","450fb6c0","418bc0")
        self.label("return")
        self.op("c9","c3")

    def spelling(self,words):
        count=len(words)-1
        table=self.end-4*count
        if table<=self.pos or table%4:
            raise ValueError("invalid switch table")
        self.end=table
        self.compare(0x48,"ff",count-1)
        self.jump("a","fallback")
        # RIP-relative table base in R11. Each signed dword is an offset
        # from this base, not from its own address and not a relocation.
        self.op("4c8d1d")
        disp=int.from_bytes(self.consume(4),"little",signed=True)
        if self.pos+disp!=table:
            raise ValueError("wrong jump table base")
        self.op("4d6314bb","4d01da","41ffe2")
        cases={table+d:words[i] for i,(d,) in enumerate(struct.iter_unpack("<i",self.raw[table:]))}
        for _ in range(count):
            self.literal(cases.pop(self.pos),result=True)
            self.jump(None,"return")
            self.branches+=1
        self.label("fallback")
        self.literal(words[-1],result=True)
        self.label("return")
        self.op("5d","c3")
        if table-self.pos>=4 or self.raw[self.pos:table]!=b"\xcc"*(table-self.pos):
            raise ValueError("switch padding")
        self.end=self.pos

    def test(self,row):
        mode=row["offsetMode"]
        if mode:
            self.op("488b55f8" if mode==1 else "488b55f0")  # prefix or vendor -> RDX
        if row["word"]:
            self.literal(row["word"])
        else:
            value=row["enumValue"]
            self.op(b"\xbf"+value.to_bytes(4,"little") if value else "33ff")
            self.call("spelling")
        self.op("498bfc","498bf5")  # RDI=data, RSI=size
        if not mode:
            self.op("33d2")
        if not row["word"]:
            self.op("488bc8")
        self.op("41b801000000" if row["exact"] else "4533c0")
        self.call("match")
        self.op("84c0")

    def reject(self):
        self.op("33c0")
        self.jump(None,"return")

    def accept(self,value):
        self.op(bytes([0xc6,3,value]),"b801000000")  # exactly one byte through saved RSI

    def vendor_guard(self,s,exit_key,cond):
        self.op("4c8b45f0","4d39e8")  # bounds must dominate the indexed byte load
        self.jump("ae",exit_key)
        self.op("4c8b45f0","4f0fbe0404")
        self.compare(0x41,"f8",s["parserUnitSeparator"])
        self.jump(cond,exit_key)

    def parser(self,s,phases):
        prefix,deployment,choices,kernel,vendor,loop,tail=phases
        self.op("4883ec10","4156","4155","4154","53","4c8bf7","488bde","498bfe")
        self.call("data")
        self.op("4c8be0","498bfe")
        self.call("size")
        self.op("4c8be8","48c745f800000000")
        for i,row in enumerate(prefix):
            self.label(("prefix",i))
            self.test(row)
            self.jump("e",("prefix",i+1))
            self.op(b"\x48\xc7\x45\xf8"+row["prefixLength"].to_bytes(4,"little"))
            if i+1<len(prefix):
                self.jump(None,("prefix",len(prefix)))
        self.label(("prefix",len(prefix)))
        self.op("4c8b45f8","4d85c0")
        self.jump("e","choices")
        for row in deployment:
            self.test(row)
            self.jump("ne","deployed")
        self.reject()
        self.label("deployed")
        self.accept(deployment[-1]["result"])
        self.jump(None,"return")
        self.label("choices")
        group=0
        for row in choices:
            self.test(row)
            if not row["groupEnd"]:
                self.jump("ne",("accept",group))
                continue
            self.jump("e",("next",group))
            self.label(("accept",group))
            self.accept(row["result"])
            self.jump(None,"return")
            self.label(("next",group))
            group+=1
        self.test(kernel[0])
        self.jump("ne","linux")
        self.test(vendor[0])
        self.jump("ne","init")
        self.reject()
        self.label("init")
        start=s["parserUnitVendorStart"]
        self.op(b"\x48\xc7\x45\xf0"+start.to_bytes(4,"little"))
        self.label("loop")
        self.vendor_guard(s,"separator","e")
        self.test(loop[0])
        self.jump("e","advance")
        self.compare(0x48,"7df0",start)
        self.jump("e","separator")
        self.reject()
        self.label("advance")
        self.op("4c8b45f0","49ffc0","4c8945f0")
        self.jump(None,"loop")
        self.label("separator")
        self.vendor_guard(s,"tail","ne")
        self.op("4c8b45f0","49ffc0","4c8945f0")
        self.label("tail")
        for row in tail:
            self.test(row)
            self.jump("ne","linux")
        self.reject()
        self.label("linux")
        self.accept(s["parserUnitLinuxResult"])
        self.label("return")
        self.op("5b","415c","415d","415e","c9","c3")

    def check(self,role,s,phases):
        self.op("55","4889e5")
        if role=="parse":
            self.parser(s,phases)
        elif role=="match":
            self.matcher()
        elif role=="spelling":
            self.spelling(s["parserUnitSpelling"])
        elif role=="raw-data":
            self.op("4883ec10")
            self.field("4883",0x3f,s["parserUnitHeapOffset"],b"\0")
            self.jump("e","local")
            self.field("4c8b",0x07,s["parserUnitHeapOffset"])
            self.op("4c8945f8")
            self.jump(None,"done")
            self.label("local")
            self.field("4c8d",0x07,s["parserUnitLocalOffset"])
            self.op("4c8945f8")
            self.label("done")
            self.op("488b45f8","c9","c3")
        elif role=="raw-size":
            self.field("488b",0x07,s["parserUnitSizeOffset"])
            self.op("5d","c3")
        else:
            self.call({"data":"raw-data","size":"raw-size","forward":"external"}[role])
            self.op("5d","c3")
        return self.pos==self.end and all(self.labels[k]==p for k,p in self.edges)


def _parser_machine_elf(sections,labels,symbols,name_of,read,s,wanted,tab,first,strings,shstr):
    names,refs=_byte_ledger(s,parser=True)
    owners,phases=_parser_plan(s,names)
    all_names=names.keys()|wanted.keys()
    # The compiler counts actual object sections and symbols before the
    # ELF writer adds the groups, RELA tables, names, stack note and null row.
    if (names.keys()&wanted.keys() or len(symbols)//24>len(all_names)+7 or
            s["machineSymbolChecks"]!=len(symbols)//24-1 or
            s["machineSectionChecks"]!=sum(r[1]==1 and r[5]>0 for r in sections)):
        return False
    if "external" in owners:
        if owners["external"] in all_names:
            return False
        all_names.add(owners["external"])
    groups,reloc,texts,pool=_byte_sections(sections,labels,read,s,tab,strings,shstr,parser=True)
    spans={i:[] for i in [pool,*texts]}
    weak_data={i for i in range(len(labels)) if labels[i]==b".rodata" and i!=pool}
    if len(weak_data)!=6:
        return False
    functions={}
    offsets={}
    seen=set()
    by_index={}
    for index,(name,info,other,section,addr,n) in enumerate(struct.iter_unpack("<IBBHQQ",symbols)):
        if not index:
            continue
        if section>=len(labels) or other or (index<first)!=(info>>4==0):
            return False
        if labels[section].startswith(b".debug_"):
            if (name,info,addr,n)!=(0,3,0,0):
                return False
            continue
        key=name_of(name)
        if not key or key in seen:
            return False
        seen.add(key)
        by_index[index]=key
        if key==owners.get("external"):
            if (info,section,addr,n)!=(0x12,0,0,0):
                return False
            continue
        if not section or not n or addr+n>sections[section][5]:
            return False
        if key in wanted:
            width,bits,local,tag=wanted[key]
            if tag or (local and (width!=4 or addr%4 or addr>=4*s["privateUnsignedVerified"])):
                return False
            if not local and (width!=1 or section not in weak_data):
                return False
            kind,raw=(1 if local else 0x21),bits.to_bytes(width,"little")
        else:
            kind,raw=names[key]
        if info!=kind or n!=len(raw) or read(sections[section][4]+addr,n)!=raw:
            return False
        if info>>4==2:
            members=(1,section,reloc[section]) if section in reloc else (1,section)
            if (addr or n!=sections[section][5] or groups.pop(index,None)!=members or
                    not sections[section][2]&0x200):
                return False
            if info==0x21:
                weak_data.remove(section)
                continue
        elif sections[section][2]&0x200:
            return False
        if info==1:
            if section!=pool:
                return False
        else:
            if section not in texts or addr%16:
                return False
            functions[index]=(section,addr,key,raw)
            offsets[key]=(section,addr)
        spans[section].append((addr,addr+n))
    if groups or weak_data or seen!=all_names:
        return False
    for section,parts in spans.items():
        base,end=sections[section][4:6]
        previous=0
        for a,b in sorted(parts):
            if (a!=(previous if section==pool else (previous+15)&~15) or
                    read(base+previous,a-previous)!=b"\xcc"*(a-previous)):
                return False
            previous=b
        if not parts or previous!=end:
            return False
    # Locally reconstruct every required fixup and every transfer. Then
    # compare independently against both the report and the actual RELA.
    expected={}
    instructions=code=branches=0
    for role,key in owners.items():
        if role=="external":
            continue
        reader=_ParserCode(names[key][1],role,owners,expected)
        if not reader.check(role,s,phases):
            return False
        instructions+=reader.count
        code+=reader.pos
        branches+=reader.branches
    if (instructions!=s["machineInstructions"] or code!=s["machineCodeBytes"] or
            branches!=s["machineBranchChecks"] or expected!=refs):
        return False
    literals={key for key,(kind,_) in names.items() if kind==1}
    calls=sum(kind==4 for _,kind in expected.values())
    if (calls!=s["abiCalls"] or {key for key,kind in expected.values() if kind==2}!=literals or
            not _integral_debug(sections,labels,symbols,name_of,read,functions,None,s,
                                extra_text=len(expected)-calls)):
        return False
    sites={(offsets[o][0],offsets[o][1]+pos):v for (o,pos),v in expected.items()}
    for section,table in reloc.items():
        previous=0
        for at,binding,addend in struct.iter_unpack("<QQq",read(*sections[table][4:6])):
            if (at<previous or addend!=-4 or
                    sites.pop((section,at))!=(by_index[binding>>32],binding&0xffffffff)):
                return False
            previous=at+4
    return not sites


def checked_empty_storage(s):
    """Distinguish storage for an empty class from a readable scalar field."""
    empty={"emptyStorageLifetimes","emptyStorageSlots","emptyStorageClears"}
    members={"booleanMembers","booleanMembersVerified"}
    keys={k for k in s if k.startswith(("emptyStorage","booleanMember"))}
    if not keys:
        return True
    if keys not in (empty,empty|members) or any(type(s[k]) is not int for k in empty):
        return False
    slots=s["emptyStorageSlots"]
    if not (slots==s["emptyStorageLifetimes"] and 0<=s["emptyStorageClears"]<=slots<=1):
        return False
    if slots and (s.get("emptyTranslationUnit") or any(type(s.get(k)) is not int or s[k]<1
                  for k in ("objectLayoutChecks","objectLifetimeChecks"))):
        return False
    if keys==empty:
        return not slots
    rows=s["booleanMembers"]
    return (type(s["booleanMembersVerified"]) is int and s["booleanMembersVerified"]==2
            and type(s.get("inertValuePrimaryChecks")) is int and s["inertValuePrimaryChecks"]>0
            and type(rows) is list and len(rows)==2 and all(type(r) is dict
                and type(r.get("bits")) is int and r["bits"]==i for i,r in enumerate(rows)))


def checked_constant_bodies(proof):
    """Match each constant-only body with a checked non-emission observation."""
    present={k for k in proof if k.startswith(("constantObject","orderingByte"))}
    if not present:
        return True
    fields={"constantObjectBodies","constantObjectAbsent"}
    category="orderingBytes" in proof
    if category:
        fields.update(("orderingBytes","orderingBytesVerified"))
    if present!=fields or any(type(proof[k]) is not int for k in fields-{"orderingBytes"}):
        return False
    n=proof["constantObjectBodies"]
    tags=proof.get("inlineTagsVerified",0)
    if (type(tags) is not int or not 0<=tags<=4096 or n!=proof["constantObjectAbsent"]
            or not 0<n<=4096 or n>(17 if category else 0)+tags):
        return False
    if not category:
        return True
    # The marker constructor, comparison constructor, thirteen friends,
    # and distinct trivial copy and move constructors have no machine entry.
    rows=proof["orderingBytes"]
    return (n>=17 and proof["orderingBytesVerified"]==4 and type(rows) is list and len(rows)==4
            and all(type(row) is dict and type(row.get("bits")) is int and row["bits"]==bits
                    for row,bits in zip(rows,(255,0,0,1))))


def inline_constant_elf(stream,sections,proof,*,reserved=()):
    """Bind scalar and mask claims to the actual, bounded ET_REL tables."""
    try:
        return _constant_elf(stream,sections,proof,reserved)
    except (KeyError,TypeError,ValueError,IndexError,OverflowError,OSError,struct.error):
        return False

def _constant_elf(stream,sections,proof,reserved=()):
    if not checked_constant_bodies(proof) or not checked_empty_storage(proof):
        return False
    wanted={}
    private_size=0
    private_align=4
    for key,width in (("inlineConstants",4),("inlineExtents",8),("privateMasks",8),("privateUnsigned",4),("inlineTags",1),
                      ("orderingBytes",1),("booleanMembers",1)):
        values=proof.get(key,[])
        count=proof.get(key+"Verified",0)
        if (not isinstance(values,list) or type(count) is not int or count!=len(values) or count>4096 or
                (key in proof)!=(key+"Verified" in proof)):
            return False
        if key=="inlineExtents" and not count and key in proof:
            return False
        local=key in ("privateMasks","privateUnsigned")
        if local and count:
            private_size+=count*width
            private_align=max(private_align,width)
        for row in values:
            if not isinstance(row,dict) or set(row)!={"name","bits"}:
                return False
            name,bits=row["name"],row["bits"]
            if (type(bits) is not int or not 0<=bits<1<<(width*8) or not isinstance(name,str)
                    or not name or "\0" in name or len(name)>1024):
                return False
            name=name.encode("utf-8")
            if name in wanted or len(name)>1024 or (key=="inlineTags" and bits!=0):
                return False
            if key=="inlineExtents" and bits!=(1<<64)-1:
                return False
            wanted[name]=(width,bits,local,key=="inlineTags")
    if wanted and (type(proof["constantValueChecks"]) is not int or len(wanted)>proof["constantValueChecks"]):
        return False

    # The native writer emits the section table last, without extended
    # numbering. Check references before lookup, including unclaimed rows.
    stream.seek(0)
    header=stream.read(64)
    end=struct.unpack_from("<Q",header,40)[0]
    stride,nsec,shstr=struct.unpack_from("<HHH",header,58)
    if (stride!=64 or nsec!=len(sections) or not 0<shstr<nsec or any(sections[0]) or
            end+64*nsec!=stream.seek(0,os.SEEK_END) or sections[shstr][1]!=3):
        return False
    spans=[]
    for _,kind,_,_,off,n,link,_,_,_ in sections:
        if link>=nsec:
            return False
        if kind!=8 and n:  # SHT_NOBITS has no extent in the file.
            if off<64 or off+n>end:
                return False
            spans.append((off,off+n))
    spans.sort()
    if any(a[1]>b[0] for a,b in zip(spans,spans[1:])):
        return False

    cap=64*1024*1024
    def read(off,n):
        if n>cap or off+n>end:
            raise ValueError("out-of-range native ELF table")
        stream.seek(off)
        data=stream.read(n)
        if len(data)!=n:
            raise ValueError("truncated native ELF table")
        return data

    def string(data,i):
        if i>=len(data):
            raise ValueError("invalid native ELF string offset")
        stop=data.find(b"\0",i,i+1025)
        if stop<0:
            raise ValueError("invalid native ELF string")
        return data[i:stop]

    symtabs=[i for i,s in enumerate(sections) if s[1]==2]
    if len(symtabs)!=1:
        return False
    tab=symtabs[0]
    _,_,_,_,offset,length,strings,first_global,_,stride=sections[tab]
    if (stride!=24 or length%24 or not 24<=length<=cap or sections[strings][1]!=3 or strings==shstr
            or not 1<=first_global<=length//24):
        return False
    names=read(*sections[strings][4:6])
    labels=read(*sections[shstr][4:6])
    if not names or names[0] or names[-1] or not labels or labels[0] or labels[-1]:
        return False
    section_names=[string(labels,s[0]) for s in sections]
    symbols=read(offset,length)
    if any(symbols[:24]):
        return False
    # No other TU may provide or import either end of a verified parser
    # edge. Check actual non-local names even under another proof family.
    if reserved and any(info>>4 and string(names,name) in reserved
                        for name,info,_,_,_,_ in struct.iter_unpack("<IBBHQQ",symbols)):
        return False
    if any(k.startswith("parserUnit") for k in proof):
        return (_checked_parser_evidence(proof) and
                _parser_machine_elf(sections,section_names,symbols,lambda name:string(names,name),read,proof,
                                    wanted,tab,first_global,strings,shstr))
    if any(k.startswith("byteUnit") for k in proof):
        return (_checked_byte_evidence(proof) and
                _byte_machine_elf(sections,section_names,symbols,lambda name:string(names,name),read,proof,
                                  wanted,tab,first_global,strings,shstr))
    groups={}
    seen=set()
    private=0
    slots=set()
    for idx,(name,info,other,section,addr,n) in enumerate(struct.iter_unpack("<IBBHQQ",symbols)):
        if (section>=nsec and section not in (0xfff1,0xfff2)) or (idx<first_global)!=(info>>4==0):
            return False
        # Closed scalar and pair transfers cannot discharge an external
        # function by omitting the entire forwarder ledger.
        if info&15==2 and not section:
            return False
        key=string(names,name)
        # A compiler-created two-field initializer still has an owned
        # body. Erasing the entire integral counter group cannot turn that
        # exact protocol into a generic scalar proof.
        if (info==2 and key.startswith(b"@") and n==len(INTEGRAL_LEAF) and 0<section<nsec and
                sections[section][2]&4 and addr+n<=sections[section][5] and
                read(sections[section][4]+addr,n)==INTEGRAL_LEAF and "integralPhysicalVerified" not in proof):
            return False
        if (info==2 and n==len(BYTE_UNIT_LEAF) and 0<section<nsec and
                sections[section][2]&4 and addr+n<=sections[section][5] and
                read(sections[section][4]+addr,n)==BYTE_UNIT_LEAF):
            return False
        if key not in wanted:
            # Omission of the entire list must not hide a real object.
            if info==0x21 or (info&15==1 and 0<section<nsec and
                               sections[section][1]==1 and sections[section][2]&7==2):
                return False
            continue
        width,bits,local,empty_tag=wanted[key]
        if (key in seen or other or not 0<section<nsec or n!=width or
                info!=(0x01 if local else 0x21)):
            return False
        seen.add(key)
        _,kind,flags,address,off,extent,link,extra,align,entry=sections[section]
        if (section_names[section]!=b".rodata" or kind!=1 or address or link or extra or entry or
                align!=(private_align if local else 16 if empty_tag else width) or off%align):
            return False
        if not local:  # STB_WEAK / STT_OBJECT, SHF_ALLOC | SHF_GROUP
            if section in groups or addr or extent!=width or flags!=0x202:
                return False
            groups[section]=idx
        else:  # STB_LOCAL / STT_OBJECT, one pool with disjoint full-width slots
            if (private not in (0,section) or flags!=2 or extent!=private_size or
                    addr%width or addr+width>extent):
                return False
            for cell in range(addr,addr+width,4):
                if cell in slots:
                    return False
                slots.add(cell)
            private=section
        if read(off+addr,width)!=bits.to_bytes(width,"little"):
            return False
    if len(seen)!=len(wanted) or len(slots)*4!=private_size:
        return False

    tracked=set(groups)
    if private:
        tracked.add(private)
    owners=set()
    for idx,(name,info,other,section,addr,n) in enumerate(struct.iter_unpack("<IBBHQQ",symbols)):
        if section in tracked:
            # An unnamed section symbol can also be a relocation target.
            if info&15==3:
                if info!=3 or name or other or addr or n:
                    return False
            elif string(names,name) not in seen:
                return False
            owners.add(idx)
    owned=set()
    for _,kind,_,_,off,n,link,signature,_,stride in sections:
        if kind==17:  # SHT_GROUP
            if link!=tab or stride!=4 or n<8 or n%4 or not 0<signature<length//24:
                return False
            data=read(off,n)
            for (member,) in struct.iter_unpack("<I",memoryview(data)[4:]):
                if not 0<member<nsec or member==private:
                    return False
                if member in tracked or signature in owners:
                    if (member in owned or n!=8 or data[:4]!=b"\1\0\0\0" or groups.get(member)!=signature):
                        return False
                    owned.add(member)
        if kind in (4,9):  # SHT_RELA, SHT_REL
            if (not 0<signature<nsec or signature in tracked or link!=tab or
                    stride!=(24 if kind==4 else 16) or n%stride):
                return False
            raw=read(off,n)
            for i in range(0,n,stride):
                symbol=struct.unpack_from("<Q",raw,i+8)[0]>>32
                if symbol>=length//24 or symbol in owners:
                    return False
                # Only the parser ledger can cover cross-unit transfers.
                # A disguised STT_NOTYPE undefined PLT target is no better.
                if (sections[signature][2]&4 and struct.unpack_from("<I",raw,i+8)[0] in (2,4) and
                        not struct.unpack_from("<H",symbols,24*symbol+6)[0]):
                    return False
    if owned!=set(groups):
        return False
    if any(k.startswith("integral") for k in proof):
        return (checked_integral_evidence(proof) and
                _integral_machine_elf(sections,section_names,symbols,lambda name:string(names,name),read,proof))
    return _pair_machine_elf(sections,symbols,read,proof)


def physical_elf(path,proof,*,executable=False,reserved=()):
    if not direct_file(path) or not elf_file(path,executable):
        return False
    size=path.stat().st_size
    with path.open("rb") as stream:
        h=stream.read(64)
        if struct.unpack_from("<H",h,52)[0]!=64:
            return False
        if executable:
            entry,offset=struct.unpack_from("<QQ",h,24)
            count=struct.unpack_from("<H",h,56)[0]
            if proof["entryAddress"]!=entry or not os.access(path,os.X_OK):
                return False
            stream.seek(offset)
            executable_entry=False
            for _ in range(count):
                kind,flags,start,address,_,length,memory,_=struct.unpack("<IIQQQQQQ",stream.read(56))
                if start+length>size or (kind==1 and length>memory):
                    return False
                if kind==1 and flags&1 and address<=entry<address+length:
                    executable_entry=True
            return executable_entry
        if proof.get("emptyObject") is True:
            constants={"inlineExtents","inlineExtentsVerified",
                       "inlineConstants","inlineConstantsVerified","privateMasks","privateMasksVerified","privateUnsigned","privateUnsignedVerified",
                       "inlineTags","inlineTagsVerified","orderingBytes","orderingBytesVerified",
                       "constantObjectBodies","constantObjectAbsent","booleanMembers","booleanMembersVerified"}
            return (not constants.intersection(proof) and not any(k.startswith(("integral","byteUnit","parserUnit")) for k in proof)
                    and checked_pair_evidence(proof) and empty_elf(stream,h,size))
        stream.seek(struct.unpack_from("<Q",h,40)[0])
        text=0
        symbols=False
        sections=[]
        for _ in range(struct.unpack_from("<H",h,60)[0]):
            sections.append(struct.unpack("<IIQQQQIIQQ",stream.read(64)))
            _,kind,flags,_,start,length,_,_,_,stride=sections[-1]
            if kind!=8 and start+length>size:
                return False
            if kind==1 and flags&4:
                text+=length
            if kind==2 and stride==24 and length>=24:
                symbols=True
        return (symbols and type(proof.get("machineCodeBytes")) is int and 0<proof["machineCodeBytes"]<=text
                and inline_constant_elf(stream,sections,proof,reserved=reserved))

def strict_safety(path):
    rows=strict_json(path,lines=True)
    # Each TU has its own policy and summary, including the two files
    # produced by one explicit provider + caller command.
    if len(rows)!=2 or rows[0]["kind"]!="policy" or rows[1]["kind"]!="summary":
        raise ValueError("expected one Strict policy and one summary")
    return rows[0],rows[1]

def checked_inline_storage(s):
    # A nonempty owner proof has at least one distinct constructor and
    # destructor, one function per adapter and a call for each specialization.
    fields=("inlineStorageFunctions","inlineStorageAbsent","inlineStorageClasses",
            "inlineStorageInstances","inlineStorageCalls")
    keys={k for k in s if k.startswith("inlineStorage")}
    if not keys:
        return True
    if (keys!=set(fields) or "emptyTranslationUnit" in s or
            any(type(s[k]) is not int or s[k]<0 for k in fields)):
        return False
    functions,absent,classes,instances,calls=(s[k] for k in fields)
    return (classes>0 and classes+instances<functions==absent<=4096 and
            instances<=calls<=1<<19)

def checked_unused_terminators(s):
    fields=("unusedNoreturnDeclarations","unusedNoreturnAbsent")
    keys={k for k in s if k.startswith("unusedNoreturn")}
    return (not keys or (keys==set(fields) and "emptyTranslationUnit" not in s and
            all(type(s[k]) is int for k in fields) and 0<s[fields[0]]==s[fields[1]]<=1<<18))

def checked_throw_declarations(s):
    fields = ("dormantThrowHelpers", "dormantThrowConstructors", "dormantThrowAbsent")
    if ({k for k in s if k.startswith("dormantThrow")} != set(fields)
            or any(type(s[k]) is not int for k in fields)):
        return False
    actual = tuple(s[k] for k in fields)
    return actual == (0, 0, 0) or ("emptyTranslationUnit" not in s and actual == (1, 1, 2))


def checked_shared_declarations(s):
    # Control counts may be included without shared ownership. The reverse
    # requires the exact control declarations and all of their absence checks.
    count = tuple("dormantCount" + field for field in (
        "Functions", "Edges", "Links", "Atomics", "Callbacks", "NotLowered", "LimitAbsent"))
    shared = tuple("dormantShared" + field for field in (
        "Functions", "Formations", "Requests", "AliasRequests", "NotLowered"))
    fields = count + shared
    if ({k for k in s if k.startswith(("dormantCount", "dormantShared"))} != set(fields)
            or any(type(s[k]) is not int for k in fields)):
        return False
    counters = tuple(s[k] for k in count)
    owners = tuple(s[k] for k in shared)
    if counters == (0,) * len(count):
        return owners == (0,) * len(shared)
    return ("emptyTranslationUnit" not in s and counters == (12, 9, 8, 4, 2, 12, 1)
            and owners in ((0,) * len(shared), (71, 15, 53, 11, 71)))


def checked_unique_declarations(s):
    fields=("dormantUniqueFunctions","dormantUniqueFormations","dormantUniqueKeys","dormantUniqueNotLowered")
    keys={k for k in s if k.startswith("dormantUnique")}
    if keys!=set(fields) or any(type(s[k]) is not int for k in fields):
        return False
    actual=tuple(s[k] for k in fields)
    return actual==(0,0,0,0) or ("emptyTranslationUnit" not in s and actual==(36,8,10,36))


def checked_text_queries(s):
    """Match the two C prototypes against the query and optional byte-service closures."""
    names=("Functions","Tables","Calls","Literals","NotLowered","TablesNotLowered",
           "CalleesNotLowered","Bridges","BridgesAbsent","Relays","RelaysAbsent")
    fields=tuple("dormantText"+suffix for suffix in names)
    keys={k for k in s if k.startswith("dormantText") and not k.startswith("dormantTextFold")}
    if not keys:
        return True
    if keys!=set(fields) or any(type(s[k]) is not int for k in fields):
        return False
    values=tuple(s[k] for k in fields)
    if not any(values):
        return True
    literals,bridges,relays=values[3],values[7],values[9]
    if bridges and (type(s.get("byteServiceClassChecks")) is not int or s["byteServiceClassChecks"]<=0):
        return False
    if s.get("parserUnitRole")=="parser":
        return ("emptyTranslationUnit" not in s and 7<=literals<=195 and
                values==(2,2,4,literals,2,2,2,2,2,0,0))
    return ("emptyTranslationUnit" not in s and 7<=literals<=195 and bridges in (0,2)
            and 0<=relays<=2 and values==(3,2,4,literals,3,2,2,bridges,bridges,relays,relays))


def checked_text_fold(s):
    fields=("dormantTextFoldFunctions","dormantTextFoldEdges","dormantTextFoldAbsent")
    keys={k for k in s if k.startswith("dormantTextFold")}
    if not keys:
        return True
    if keys!=set(fields) or "emptyTranslationUnit" in s or any(type(s[k]) is not int for k in fields):
        return False
    return tuple(s[k] for k in fields)==(2,1,2)


def checked_scalar_projections(s):
    fields=("dormantScalarProjections","dormantScalarAbsent")
    keys={k for k in s if k.startswith("dormantScalar")}
    if not keys:
        return True
    if keys!=set(fields) or "emptyTranslationUnit" in s or any(type(s[k]) is not int for k in fields):
        return False
    return tuple(s[k] for k in fields) in ((4,4),(5,5))


def checked_string_declarations(s):
    fields=("dormantStringFunctions","dormantStringLimits","dormantStringEdges",
            "dormantStringIncoming","dormantStringRoots","dormantStringAbsent")
    keys={k for k in s if k.startswith("dormantString")}
    adapter=("dormantAdapterFunctions","dormantAdapterEdges","dormantAdapterRoots","dormantAdapterAbsent")
    clients={k for k in s if k.startswith("dormantAdapter")}
    if clients and (clients!=set(adapter) or any(type(s[k]) is not int for k in adapter) or
                    tuple(s[k] for k in adapter)!=(12,12,7,12)):
        return False
    if not keys:
        return not clients and s.get("dormantFloatFunctions")!=20
    if keys!=set(fields) or "emptyTranslationUnit" in s or any(type(s[k]) is not int for k in fields):
        return False
    expected=(150,2,325,277,26,152) if clients else (150,2,325,273,24,152)
    if s.get("parserUnitRole")=="parser":
        if clients:
            return False
        expected=(148,2,325,275,26,150)
    return (tuple(s[k] for k in fields)==expected and
            s.get("dormantFloatFunctions")==20 and checked_float_predicates(s) and
            checked_decimal_methods(s) and s.get("dormantDecimalMethods",0)>=100 and
            checked_view_methods(s) and s.get("dormantViewMethods",0)>=37 and
            checked_throw_declarations(s) and s["dormantThrowHelpers"]==1 and
            checked_inline_storage(s) and s.get("inlineStorageClasses",0)>=2)


def checked_float_predicates(s):
    fields=("dormantFloatFunctions","dormantFloatEdges","dormantFloatAbsent")
    keys={k for k in s if k.startswith("dormantFloat")}
    if not keys:
        return True
    if keys!=set(fields) or "emptyTranslationUnit" in s or any(type(s[k]) is not int for k in fields):
        return False
    counts=tuple(s[k] for k in fields)
    return counts==(19,18,19) or (counts==(20,20,20) and checked_decimal_methods(s) and
                                  checked_view_methods(s) and s.get("dormantDecimalMethods",0)>=47 and
                                  s.get("dormantViewMethods",0)>=9)


def checked_exception_handles(s):
    fields=("dormantExceptionFunctions","dormantExceptionEdges","dormantExceptionNotLowered")
    keys={k for k in s if k.startswith("dormantException")}
    if keys!=set(fields) or any(type(s[k]) is not int for k in fields):
        return False
    actual=tuple(s[k] for k in fields)
    return actual==(0,0,0) or ("emptyTranslationUnit" not in s and actual==(21,11,21))

def checked_decimal_methods(s):
    fields={"dormantDecimalMethods","dormantDecimalAbsent"}
    keys={k for k in s if k.startswith("dormantDecimal")}
    return not keys or (keys==fields and "emptyTranslationUnit" not in s and
                        all(type(s[k]) is int for k in fields) and
                        0<s["dormantDecimalMethods"]==s["dormantDecimalAbsent"]<=4096)


def checked_view_methods(s):
    fields=("dormantViewMethods","dormantViewAbsent","dormantViewFailureCalls")
    keys={k for k in s if k.startswith("dormantView")}
    if not keys:
        return True
    if (keys!=set(fields) or "emptyTranslationUnit" in s or not checked_unused_terminators(s) or
            any(type(s[k]) is not int for k in fields)):
        return False
    methods,absent,calls=(s[k] for k in fields)
    return 0<methods==absent<=4096 and 0<=calls<=254*s.get("unusedNoreturnDeclarations",0)

def checked_borrowed_table(s):
    fields={"borrowedTableAbsent","borrowedLookupAbsent","borrowedTableUses"}
    keys={k for k in s if k.startswith(("borrowedTable","borrowedLookup"))}
    return (not keys or (keys==fields and "emptyTranslationUnit" not in s and
            s["borrowedTableAbsent"] is True and s["borrowedLookupAbsent"] is True and
            type(s["borrowedTableUses"]) is int and s["borrowedTableUses"]==2))

def checked_evidence(policy,s,diag,dep,source,obj,*,reserved=()):
    if (not checked_constant_bodies(s) or not checked_empty_storage(s) or not checked_inline_storage(s)
            or not checked_unused_terminators(s) or not checked_exception_handles(s) or
            not checked_shared_declarations(s) or not checked_throw_declarations(s) or
            not checked_text_queries(s) or not checked_text_fold(s) or
            not checked_scalar_projections(s) or not checked_string_declarations(s) or
            not checked_unique_declarations(s) or not checked_float_predicates(s) or
            not checked_view_methods(s) or not checked_decimal_methods(s) or not checked_borrowed_table(s)):
        return False
    if (policy["schema"]!="cxc.native.safety.v1" or policy["backend"]!="native" or
            policy["frontend"]!="CXCfronted" or policy["scope"]!="native-runtime-scope-v1" or
            policy["rulesScope"]!="native-language-rules-v1" or type(policy["mode"]) is not int or
            policy["mode"]!=1 or policy["cxxEdition"]!=29 or not isinstance(policy["fullStrict"],bool)):
        return False
    if not all(s[k] is True for k in ("accepted","validatedABI","validatedLowIR","validatedMachine","validatedObject")):
        return False
    # Mirror only the ungrouped aggregate invariants of NativeStrictReport.
    # fullStrict describes language coverage, not this program's acceptance.
    counters=("unsafe errors functions initializedFunctions sourceFunctionsChecked constantOnlyFunctions "
              "cfgNodes cfgWorkSteps abiFunctions abiSymbolChecks machineFunctions machinePrunedFunctions "
              "machineMirInstructions machineInstructions machineCodeBytes objectBytes").split()
    if (any(type(s[k]) is not int or s[k]<0 for k in counters) or s["unsafe"] or s["errors"] or
            s["objectBytes"]!=obj.stat().st_size or not physical_elf(obj,s,reserved=reserved)):
        return False
    unused=s.get("unusedInlineEnumFunctions",0)
    if type(unused) is not int or unused<0:
        return False
    if unused:
        for semantic,physical in (("enumComparisonChecks","enumLowirComparisons"),("enumParameterChecks","enumAbiParameterChecks")):
            if (type(s.get(semantic)) is not int or type(s.get(physical)) is not int or
                    s[physical]<0 or s[semantic]!=s[physical]+unused):
                return False
    empty=("emptyTranslationUnit","emptyLowIR","emptyObject")
    if any(k in s for k in empty):
        zero=counters[:-1]+("statements expressions returns cfgBlocks cfgInstructions machineRelocationChecks "
                            "machineBranchChecks abiCalls abiReturnChecks abiParameterChecks abiRegisterArguments "
                            "abiStackArguments abiStackArgumentBytes").split()
        if unused or not all(s.get(k) is True for k in empty) or any(type(s[k]) is not int or s[k]!=0 for k in zero):
            return False
    elif (s["functions"]!=s["initializedFunctions"] or s["sourceFunctionsChecked"]!=s["functions"]+
            s["constantOnlyFunctions"]+unused-int("integralPhysicalVerified" in s or "byteUnitPhysicalVerified" in s) or
            not s["cfgWorkSteps"]>=s["cfgNodes"]>=s["functions"]>=s["machineFunctions"]>0 or
            s["abiFunctions"]!=s["machineFunctions"]+s["machinePrunedFunctions"] or
            s["abiSymbolChecks"]!=s["machineFunctions"] or not s["machineMirInstructions"] or
            not s["machineCodeBytes"]>=s["machineInstructions"]>=s["machineFunctions"]):
        return False
    for row in (diag,dep):
        if (row["source"]!=source or row["target"]!="linux-x64" or
                row["complete"] is not True or row["accepted"] is not True):
            return False
    return (diag["schema"]=="cxc.native-diagnostic-facts.v1" and diag["scope"]=="native-production-diagnostics-v1" and
            diag["frontend"]=="CXCfronted" and type(diag["omittedDiagnostics"]) is int and
            not diag["omittedDiagnostics"] and isinstance(diag["diagnostics"],list) and
            type(diag["diagnosticCount"]) is int and diag["diagnosticCount"]==len(diag["diagnostics"]) and
            all(d["severity"] in ("warning","note","remark") for d in diag["diagnostics"]) and
            dep["schema"]=="cxc.native-tu-dependencies.v1" and dep["scope"]=="native-tu-dependencies-v1" and
            dep["safety"]=="strict" and dep["cxxEdition"]==29 and dep["object"]==str(obj) and
            dep["objectBytes"]==s["objectBytes"])

def physical_inputs(dep,root,sysroot,source_sha,seen):
    identifiers={}
    paths=set()
    found=False
    for record in dep["inputs"]:
        raw=record["path"]
        if raw in paths:
            return False
        paths.add(raw)
        path=Path(raw).resolve(strict=True)
        if not (path.is_relative_to(root) or path.is_relative_to(sysroot)):
            return False
        if path not in seen:
            st=path.stat()
            seen[path]=(st.st_dev,st.st_ino,st.st_size,sha256(path))
        key=(record["device"],record["inode"])
        if seen[path]!=(*key,record["bytes"],record["sha256"]):
            return False
        identifiers[key]=record["bytes"]
        if raw==dep["source"]:
            found=source_sha==record["sha256"]
    return found and dep["inputIdentities"]==len(identifiers) and dep["inputBytes"]==sum(identifiers.values())

def strict_object_accepted(action,policy,summary,diagnostic,dependency,object_path,*,identity=None,seen=None):
    return verify_strict_object(action,object_path,identity,seen,(policy,summary,diagnostic,dependency))

def verify_strict_object(action,object_path,identity,seen,expected=None,*,parser_rows=None,reserved=()):
    return _verify_strict_object(action,object_path,identity,seen,expected,parser_rows,reserved)

def _verify_strict_object(action,object_path,identity,seen,expected,parser_rows,reserved,paired=None):
    try:
        if action.get("rc")!=0 or action.get("stage")!="S40strict" or not object_path.is_absolute():
            return False
        root=Path(action["cwd"]).parent
        ident=action["id"]
        if not safe_source_id(ident):
            return False
        item=dict(source=str(root/source_relative(ident)),flags=source_flags(ident))
        directory=object_path.parent
        output=directory.parents[len(Path(ident).parts)]
        if (item["source"]!=action["source"] or directory!=output/"objects"/ident or
                action["object"]!=str(object_path) or object_path!=directory/"unit.obj" or
                action["objectBytes"]!=object_path.stat().st_size):
            return False
        sysroot=Path(action["sysroot"])
        if identity is None:
            identity=strict_identity(Path(action["producer"]),sysroot,action["sdkComponent"],output)
        base=base_command(identity["producer"],sysroot,identity["sdkComponent"])
        if paired is None:
            if (any(key.startswith("strictPair") for key in action) or
                    (ident in PARSER_IDS and (output/"objects"/PARSER_IDS[0]/"compile.pair.json").exists())):
                return False
            argv,prefix=compile_command(base,root,item,directory,True),directory/"compile"
        else:
            argv,prefix,headers=paired
        if (not identity_matches(action,identity) or output.name!="generation"+str(identity["generation"]) or
                not process_matches(action,argv,root/"dev",prefix)):
            return False
        for key,sha,name in (("object","objectSha256","unit.obj"),("safetyReport","safetySha256","safety.jsonl"),
                             ("diagnosticFacts","diagnosticSha256","diagnostics.json"),
                             ("dependencyFacts","dependencySha256","dependencies.json")):
            file=directory/name
            if action[key]!=str(file) or not direct_file(file) or sha256(file)!=action[sha]:
                return False
        safety=strict_safety(directory/"safety.jsonl")
        diag=strict_json(directory/"diagnostics.json")
        dep=strict_json(directory/"dependencies.json")
        if expected is not None and record_digest((*safety,diag,dep))!=record_digest(expected):
            return False
        for key,value in zip(("safetyPolicy","safetySummary"),safety):
            if key in action and record_digest(action[key])!=record_digest(value):
                return False
        if (not checked_evidence(*safety,diag,dep,action["source"],object_path,reserved=reserved) or
                not physical_inputs(dep,root,sysroot,action["sourceSha256"],{} if seen is None else seen)):
            return False
        summary=safety[1]
        if paired is None:
            if summary.get("parserUnitRole")=="caller":
                return False
        else:
            if (summary.get("parserUnitRole")!=action["strictPairRole"] or
                    dep.get("cacheable") is not True or dep.get("volatileTime") is not False or
                    dep.get("resourceEmbed") is not False):
                return False
            headers.append({row["path"]:record_digest(row) for row in dep["inputs"]
                            if row["path"]!=dep["source"]})
        if parser_rows is not None and "parserUnitRole" in summary:
            owner,=(row["name"] for row in summary["parserUnitFunctions"] if row["binding"]==1)
            parser_rows.append((owner,summary["parserUnitExternal"]))
        return True
    except INVALID:
        return False

def strict_link_accepted(link,identity,actions,root,output):
    try:
        binary=output/"cxc"
        facts=output/"link.json"
        objects=[a["object"] for a in actions]
        if (not objects or len(set(objects))!=len(objects) or
                any(a["accepted"] is not True or not identity_matches(a,identity) or
                    a["object"]!=str(output/"objects"/a["id"]/"unit.obj") or
                    sha256(a["object"])!=a["objectSha256"] for a in actions)):
            return False
        members=_parser_members(actions)
        if ((members and not verify_strict_pair(root,output,*members,identity=identity)) or
                any("strictPairRole" in a and not (members and a["id"] in PARSER_IDS) for a in actions)):
            return False
        base=base_command(identity["producer"],identity["sysroot"],identity["sdkComponent"])
        argv=[*base,"--linker=cxclinker","--link-facts",facts,*objects,"-o",binary]
        if (output.name!="generation"+str(identity["generation"]) or not identity_matches(link,identity) or
                not process_matches(link,argv,root/"dev",output/"link") or link["exitCode"]!=0 or
                link["facts"]!=str(facts) or link["linkFacts"]!=str(facts) or link["output"]!=str(binary) or
                link["inputsSha256"]!=record_digest([a["actionSha256"] for a in actions]) or
                sha256(facts)!=link["factsSha256"] or sha256(binary)!=link["outputSha256"] or
                binary.samefile(identity["producer"])):
            return False
        report=strict_json(facts)
        proof=report["proof"]
        counts=("objects","archiveMembersSelected","runtimeCoreObjects","runtimeSupportObjects")
        return (report["schema"]=="cxc.native-link-facts.v1" and report["requested"]=="cpu" and
                record_digest(proof)==record_digest(link["proof"]) and proof["scope"]=="native-link-scope-v1" and
                proof["linker"]=="cxclinker" and proof["target"]=="linux-x86_64" and
                proof["runtimeScope"]=="native-runtime-scope-v1" and proof["sdkScope"]=="native-sdk-installed-v1" and
                proof["sdkRoot"]==str(Path(identity["sysroot"]).parent) and proof["sdkSysroot"]==identity["sysroot"] and
                all(proof[k] is True for k in ("accepted","validatedInputs","validatedImage")) and
                all(type(proof[k]) is int and proof[k]>=0 for k in counts) and
                report["archives"]["selectedMembers"]==proof["archiveMembersSelected"] and
                proof["objects"]==len(objects)+sum(proof[k] for k in counts[1:]) and
                proof["executableBytes"]==binary.stat().st_size and physical_elf(binary,proof,executable=True))
    except INVALID:
        return False

def compile_native_unit(root,base,output,item,*,identity=None,seen=None):
    directory=output/"objects"/item["id"]
    directory.mkdir(parents=True)
    action,_=invoke(compile_command(base,root,item,directory,identity is not None),root/"dev",directory/"compile")
    return _unit_action(action,item,directory,identity,seen)

def _unit_action(action,item,directory,identity,seen):
    obj=directory/"unit.obj"
    safety=directory/"safety.jsonl"
    diagnostic=directory/"diagnostics.json"
    dependency=directory/"dependencies.json"
    action.update(id=item["id"],source=item["source"],sourceSha256=item["sha256"],object=str(obj),
                  diagnosticFacts=str(diagnostic),dependencyFacts=str(dependency),
                  objectBytes=obj.stat().st_size if obj.is_file() and not obj.is_symlink() else 0)
    if identity is not None:
        # Keep the (large) policy and summary in one raw JSONL file. Digest
        # the exact bytes, including whitespace, before accepting the row.
        action.update(identity,safetyReport=str(safety),accepted=False)
        if "strictPairRole" in action:
            # The provider can finish before the caller is refused. Retain
            # every available file, but admission waits for the whole pair.
            for key,file in (("objectSha256",obj),("diagnosticSha256",diagnostic),
                             ("dependencySha256",dependency),("safetySha256",safety)):
                if direct_file(file):
                    action[key]=sha256(file)
        elif action["rc"]==0:
            try:
                action.update(objectSha256=sha256(obj),diagnosticSha256=sha256(diagnostic),
                              dependencySha256=sha256(dependency),safetySha256=sha256(safety))
                action["actionSha256"]=action_digest(action)
                action["accepted"]=verify_strict_object(action,obj,identity,seen)
            except INVALID:
                pass
    else:
        action["accepted"]=ordinary_object_accepted(action,json_file(diagnostic),json_file(dependency),obj)
        if action["accepted"]:
            action.update(objectSha256=sha256(obj),diagnosticSha256=sha256(diagnostic),
                          dependencySha256=sha256(dependency))
    return action

# Only this production graph edge has a closed mixed-TU command. The
# inventory selects the command, never the proof of either participant.
PARSER_IDS=("native/target","target/target")
PARSER_ROLES=("caller","parser")
PAIR_PROCESS=("argv","cwd","rc","startedNs","elapsedNs","timedOut","stdout","stderr")

def _parser_members(items):
    members={}
    for item in items:
        ident=item["id"]
        if ident in PARSER_IDS:
            if ident in members:
                raise ValueError("duplicate Strict parser unit")
            members[ident]=item
    return tuple(members[key] for key in PARSER_IDS) if len(members)==2 else ()

def _parser_inputs(root,items):
    for ident,item in zip(PARSER_IDS,items):
        path=root/source_relative(ident)
        if (item["id"]!=ident or item["flags"]!=[] or not path.is_absolute() or
                path.resolve(strict=True)!=path or item["source"]!=str(path) or
                item["sha256"]!=sha256(path)):
            raise ValueError("Strict parser input differs: "+ident)
    if Path(items[0]["source"]).samefile(items[1]["source"]):
        raise ValueError("aliased Strict parser inputs")

def _parser_command(root,base,output,caller,provider):
    first,second=(output/"objects"/ident for ident in PARSER_IDS)
    return compile_command(base,root,caller,first,True,provider=(provider["source"],second)),first/"compile"

def _pair_record(actions):
    # One physical process record. Bind both TU ledgers and actual streams
    # before adding its digest to each independently ordered action.
    caller,provider=actions
    process={k:caller[k] for k in PAIR_PROCESS}
    if (type(process["startedNs"]) is not int or process["startedNs"]<=0 or
            record_digest(process)!=record_digest({k:provider[k] for k in PAIR_PROCESS})):
        raise ValueError("different Strict parser processes")
    for key in ("stdout","stderr"):
        path=Path(process[key])
        if not direct_file(path):
            raise ValueError("invalid Strict parser stream")
        process[key+"Sha256"]=sha256(path)
    units=[{k:v for k,v in a.items() if k not in PAIR_PROCESS and
            k not in ("strictPairSha256","accepted","actionSha256")} for a in actions]
    return dict(schema="cxc.native-strict-parser-pair.v1",process=process,units=units)

def verify_strict_pair(root,output,caller,provider,*,identity,seen=None,parser_rows=None):
    """Authenticate both files as one operation, never as independent compiles."""
    return (all(isinstance(a,dict) and a.get("accepted") is True for a in (caller,provider)) and
            _verify_strict_pair(root,output,caller,provider,identity,seen,parser_rows))

def _verify_strict_pair(root,output,caller,provider,identity,seen,parser_rows):
    try:
        actions=(caller,provider)
        if (identity["stage"]!="S40strict" or type(identity["generation"]) is not int or
                identity["generation"] not in (1,2) or output.name!="generation"+str(identity["generation"]) or
                identity["producer"]!=str(Path(identity["sysroot"]).parent/"bin/cxc")):
            return False
        base=base_command(identity["producer"],identity["sysroot"],identity["sdkComponent"])
        items=[dict(id=a["id"],source=a["source"],flags=[],sha256=a["sourceSha256"]) for a in actions]
        _parser_inputs(root,items)
        argv,prefix=_parser_command(root,base,output,*items)
        side=prefix.with_suffix(".pair.json")
        if (not direct_file(side) or side.stat().st_size>MAX_REPORT or
                any(p.name.startswith("compile.") for p in (output/"objects"/PARSER_IDS[1]).iterdir())):
            return False
        digest=sha256(side)
        rows=[]
        headers=[]
        if seen is None:
            seen={}
        for role,a in zip(PARSER_ROLES,actions):
            obj=output/"objects"/a["id"]/"unit.obj"
            if (a["cwd"]!=str(root/"dev") or a["strictPairRole"]!=role or a["strictPairSha256"]!=digest or
                    not _verify_strict_object(a,obj,identity,seen,None,rows,(),(argv,prefix,headers))):
                return False
        # Match the compiler's captured-header relation, including physical
        # identity and file contents. An alternate same-byte tree is distinct.
        customer,source=headers
        if (not source or provider["source"] in customer or caller["source"] in source or
                not source.items()<=customer.items()):
            return False
        # The owner and the imported name have both been verified against
        # the object symbol tables, the PLT fixup and the machine proofs.
        (owner,external),(definition,other)=rows
        if (not external or definition!=external or owner==definition or other or
                record_digest(_pair_record(actions))!=digest):
            return False
        if parser_rows is not None:
            parser_rows.extend(rows)
        return True
    except INVALID:
        return False

def compile_native_pair(root,base,output,caller,provider,*,identity,seen=None):
    """Submit one Strict command, then publish caller and provider in that order."""
    items=(caller,provider)
    _parser_inputs(root,items)
    if (not output.is_absolute() or not identity or identity["stage"]!="S40strict" or
            output.name!="generation"+str(identity["generation"]) or
            base!=base_command(identity["producer"],identity["sysroot"],identity["sdkComponent"])):
        raise ValueError("Strict parser command identity differs")
    directories=[output/"objects"/key for key in PARSER_IDS]
    for directory in directories:
        directory.mkdir(parents=True)
    argv,prefix=_parser_command(root,base,output,*items)
    started=time.time_ns()
    process,_=invoke(argv,root/"dev",prefix)
    actions=[]
    for role,item,directory in zip(PARSER_ROLES,items,directories):
        row=dict(process,argv=list(process["argv"]),startedNs=started,strictPairRole=role)
        actions.append(_unit_action(row,item,directory,identity,seen))
    wire=_record_bytes(_pair_record(actions))
    with prefix.with_suffix(".pair.json").open("xb") as report:
        report.write(wire)
    digest=hashlib.sha256(wire).hexdigest()
    for a in actions:
        a["strictPairSha256"]=digest
        a["actionSha256"]=action_digest(a)
    accepted=process["accepted"] and _verify_strict_pair(root,output,*actions,identity,seen,None)
    for a in actions:
        a["accepted"]=accepted
    return actions

def link_native_units(root,base,output,actions,*,identity=None):
    binary=output/"cxc"
    facts=output/"link.json"
    objects=[a["object"] for a in actions]
    link,_=invoke([*base,"--linker=cxclinker","--link-facts",facts,*objects,"-o",binary],
                  root/"dev",output/"link")
    image=json_file(facts)
    proof=image.get("proof") if isinstance(image,dict) else None
    link.update(proof=proof,linkFacts=str(facts),facts=str(facts),output=str(binary),exitCode=link["rc"])
    if identity is not None:
        link.update(identity,accepted=False)
        if link["rc"]==0:
            try:
                link.update(factsSha256=sha256(facts),outputSha256=sha256(binary),
                            inputsSha256=record_digest([a["actionSha256"] for a in actions]))
                link["actionSha256"]=action_digest(link)
                link["accepted"]=strict_link_accepted(link,identity,actions,root,output)
            except INVALID:
                pass
    else:
        link["accepted"]=(link["rc"]==0 and elf_file(binary,True) and isinstance(proof,dict) and
                          proof.get("accepted") is True and proof.get("validatedInputs") is True and
                          proof.get("validatedImage") is True and proof.get("linker")=="cxclinker" and
                          proof.get("executableBytes")==binary.stat().st_size)
    return link

def checked_parser_closure(rows):
    """A forwarding object alone proves the call site, never its definition.

    During complete-generation verification each owner below has already
    passed both the in-file and ledger checks. A same-named scalar body,
    alternate symbol or unverified external cannot supply the parser.
    """
    defined=set()
    providers=set()
    required=set()
    for name,external in rows:
        if name in defined:
            return False
        defined.add(name)
        if external:
            required.add(external)
        else:
            providers.add(name)
    return required<=providers


def checked_strict_actions(root,output,inventory,state,identity):
    """Authenticate the ordered, complete observed set before linking and on replay."""
    seen={}
    parser_rows=[]
    if (not inventory or len(state["actions"])!=len(inventory) or
            state["attempted"]!=len(inventory) or state["accepted"]!=len(inventory) or state["notAttempted"]!=0 or
            any(state[k]!=identity[k] for k in STRICT_IDS)):
        raise ValueError("Strict generation or action count differs")
    paired=_parser_members(inventory)
    reserved=()
    if paired:
        _parser_inputs(root,paired)
        actions=_parser_members(state["actions"])
        if not actions or not verify_strict_pair(root,output,*actions,identity=identity,seen=seen,parser_rows=parser_rows):
            raise ValueError("Strict parser pair differs")
        reserved=tuple(name.encode() for name,_ in parser_rows)
    for action,item in zip(state["actions"],inventory):
        directory=output/"objects"/item["id"]
        if (action["accepted"] is not True or action["id"]!=item["id"] or
                action["source"]!=item["source"] or action["sourceSha256"]!=item["sha256"] or
                action["cwd"]!=str(root/"dev") or action["object"]!=str(directory/"unit.obj") or
                (not (paired and item["id"] in PARSER_IDS) and
                 not verify_strict_object(action,directory/"unit.obj",identity,seen,parser_rows=parser_rows,
                                          reserved=reserved))):
            raise ValueError("Strict object or report changed: "+item["id"])
    if not checked_parser_closure(parser_rows):
        raise ValueError("Strict parser provider absent or ambiguous")
    return len(seen)

def verify_strict_generations(receipt,root,output,inventory):
    """Offline verification against the caller's independent ordered Make inventory."""
    try:
        if (receipt["schema"]!=SCHEMA or receipt["stage"]!="S40strict" or receipt["safety"]!="strict" or
                receipt["status"]!="accepted" or receipt["blockedAt"] is not None or
                receipt["sourceRoot"]!=str(root) or receipt["sourceCount"]!=len(inventory) or
                receipt["sourceBytes"]!=sum(item["sourceBytes"] for item in inventory) or
                receipt["sourceInventory"]!=inventory):
            return False
        producer=Path(receipt["seedCompiler"])
        sysroot=Path(receipt["seedSysroot"])
        dev=root/"dev"
        manifest=receipt["manifestQuery"]
        if (manifest["accepted"] is not True or not process_matches(manifest,
                ["make","--no-print-directory","-f","-","s40-native-sources"],dev,output/"manifest")):
            return False
        names=Path(manifest["stdout"]).read_text(encoding="ascii").splitlines()
        ordered=build_inventory(root,names)
        for item in ordered:
            item["sha256"]=sha256(item["source"])
        if ordered!=inventory:
            return False
        installed_sha=None
        for n in (1,2):
            state=receipt["generation"+str(n)]
            folder=output/("generation"+str(n))
            identity=strict_identity(producer,sysroot,receipt["sdkComponent"],folder)
            version=state["version"]
            if ((installed_sha is not None and installed_sha!=identity["sdkSha256"]) or
                    version["accepted"] is not True or not process_matches(version,
                        [producer,"--backend=native","--version","--json"],dev,folder/"version") or
                    version_accepted(version,Path(version["stdout"]).read_bytes(),producer)!=(True,version["report"]) or
                    state["verifiedInputs"]!=checked_strict_actions(root,folder,inventory,state,identity) or
                    state["link"]["accepted"] is not True or
                    not strict_link_accepted(state["link"],identity,state["actions"],root,folder)):
                return False
            binary=folder/"cxc"
            sdk=folder/"sdk"
            driver=sdk/"bin/cxc"
            install=state["install"]
            report=strict_json(Path(install["stdout"]))
            install_argv=[install["argv"][0],"-B",root/"sdk/install_native_minimal.py","--compiler",binary,
                          "--root",sdk,"--target","linux-x64","--component","freestanding-runtime","--json"]
            if (install["accepted"] is not True or not process_matches(install,install_argv,root,folder/"install") or
                    report["schema"]!="cxc.native-sdk-install.v1" or report["accepted"] is not True or
                    report["root"]!=str(sdk) or report["driver"]!=str(driver) or report["sysroot"]!=str(sdk/"sysroot") or
                    state["binary"]!=str(binary) or state["binarySha256"]!=state["link"]["outputSha256"] or
                    state["installedDriver"]!=str(driver) or state["installedSysroot"]!=str(sdk/"sysroot") or
                    not direct_file(driver) or driver.samefile(producer) or driver.samefile(binary) or
                    sha256(driver)!=state["binarySha256"]):
                return False
            installed_sha=strict_sdk_digest(sdk/"sysroot")
            tests=state["productTests"]
            product_argv=[tests["argv"][0],dev/"tests/native_s39_cpp2_scalar_cli.py","--compiler",driver,
                          "--sysroot",sdk/"sysroot","--sdk-component","freestanding-runtime",
                          "--directory",folder/"product-tests"]
            if (installed_sha!=state["installedSdkSha256"] or state["test"]["accepted"] is not True or
                    not process_matches(state["test"],[binary,"--version"],dev,folder/"execute") or
                    tests["accepted"] is not True or not process_matches(tests,product_argv,dev,folder/"product-tests")):
                return False
            producer=driver
            sysroot=sdk/"sysroot"
        return True
    except INVALID:
        return False

def version_accepted(rec, stdout, producer):
    try: version=json.loads(stdout)
    except (ValueError,UnicodeError):return False,None
    return (rec["rc"]==0 and version.get("backend")=="native" and version.get("frontend")=="CXCfronted" and
            version.get("inProcess") is True and Path(version.get("executable","")).resolve()==producer),version

def run_generation(root, producer, sysroot, output, source_inventory, state, checkpoint,
                   component="freestanding-runtime", *, stage="S40", jobs=1):
    output.mkdir()
    strict=stage=="S40strict"
    identity=None
    if strict:
        try:
            identity=strict_identity(producer,sysroot,component,output)
        except INVALID:
            return {"phase":"identity","message":"Strict producer or installed SDK identity rejected"}
        state.update(identity)
    else:
        state.update(producer=str(producer),producerSha256=sha256(producer),stage=stage)
    query,raw=invoke([producer,"--backend=native","--version","--json"],root/"dev",output/"version")
    query["accepted"],query["report"]=version_accepted(query,raw,producer)
    state["version"]=query
    checkpoint()
    if not query["accepted"]:
        return {"phase":"version","message":"actual Native CXC producer identity query rejected"}
    base=base_command(producer,sysroot,component)
    observed={}
    members=_parser_members(source_inventory) if strict else ()

    # Parallel compiles publish in authoritative Make order. Every failure
    # remains visible and prevents the link, even in the last worker.
    first_error=None
    with ThreadPoolExecutor(max_workers=jobs) as pool:
        pending=[]
        pair=None
        for item in source_inventory:
            if members and item["id"] in PARSER_IDS:
                if pair is None:
                    pair=pool.submit(compile_native_pair,root,base,output,*members,identity=identity,seen=observed)
                pending.append((pair,PARSER_IDS.index(item["id"])))
            else:
                future=pool.submit(compile_native_unit,root,base,output,item,identity=identity,seen=observed)
                pending.append((future,None))
        for future,index in pending:
            action=future.result() if index is None else future.result()[index]
            state["actions"].append(action)
            state["attempted"]+=1
            state["accepted"]+=int(action["accepted"])
            state["notAttempted"]-=1
            if not action["accepted"] and first_error is None:
                first_error={"phase":"compile","id":action["id"],"source":action["source"],
                             "rc":action["rc"],"message":f"required {stage} production object rejected"}
            if state["attempted"]%32==0:
                checkpoint()
    checkpoint()
    if first_error:
        return first_error
    if sha256(producer)!=state["producerSha256"]:
        return {"phase":"identity","message":"producer changed during compilation"}
    if strict:
        try:
            if identity!=strict_identity(producer,sysroot,component,output):
                raise ValueError("Strict SDK changed during compilation")
            state["verifiedInputs"]=checked_strict_actions(root,output,source_inventory,state,identity)
        except INVALID as ex:
            return {"phase":"identity","message":"Strict input recheck failed: "+str(ex)}
    else:
        # Verify the complete selected input set before internal linking. Reused
        # headers share one physical read and must agree across all consumers.
        seen={}
        for action in state["actions"]:
            if sha256(action["object"])!=action["objectSha256"] or sha256(action["dependencyFacts"])!=action["dependencySha256"]:
                return {"phase":"identity","id":action["id"],"message":"object or dependency evidence changed"}
            facts=json_file(Path(action["dependencyFacts"]))
            for record in facts.get("inputs",[]):
                path=Path(record["path"]).resolve(strict=True)
                if not (path.is_relative_to(root) or path.is_relative_to(sysroot)):
                    return {"phase":"identity","id":action["id"],"message":f"outside source and SDK: {path}"}
                if path not in seen:
                    seen[path]=(path.stat().st_size,sha256(path))
                if seen[path]!=(record["bytes"],record["sha256"]):
                    return {"phase":"identity","id":action["id"],"message":f"producer input changed: {path}"}
        state["verifiedInputs"]=len(seen)
    binary=output/"cxc"
    link=link_native_units(root,base,output,state["actions"],identity=identity)
    state["link"]=link
    checkpoint()
    if not link["accepted"]:
        return {"phase":"link","rc":link["rc"],"message":"actual full native link not accepted"}
    state.update(binary=str(binary),binarySha256=sha256(binary))
    # Discovery binds the selected SDK to its running driver. Use the newly
    # linked compiler to build the entire runtime in a fresh installation,
    # never relabel the preceding generation's compiler or runtime.
    install_root=output/"sdk"
    install,raw=invoke([sys.executable,"-B",root/"sdk/install_native_minimal.py",
        "--compiler",binary,"--root",install_root,"--target","linux-x64",
        "--component","freestanding-runtime","--json"],root,output/"install")
    try:
        report=json.loads(raw)
    except (ValueError,UnicodeError):
        report=None
    installed=install_root/"bin/cxc"
    install["accepted"]=(install["rc"]==0 and isinstance(report,dict) and
        report.get("accepted") is True and report.get("root")==str(install_root) and
        report.get("driver")==str(installed) and elf_file(installed,True) and
        sha256(installed)==state["binarySha256"] and (install_root/"sysroot").is_dir())
    state["install"]=install
    checkpoint()
    if not install["accepted"]:
        return {"phase":"install","rc":install["rc"],"message":"new compiler did not build its SDK"}
    state.update(installedDriver=str(installed),installedSysroot=str(install_root/"sysroot"))
    if strict:
        try:
            state["installedSdkSha256"]=strict_sdk_digest(install_root/"sysroot")
        except INVALID:
            return {"phase":"install","message":"fresh Strict SDK identity rejected"}
    test,_=invoke([binary,"--version"],root/"dev",output/"execute")
    test["exitCode"]=test["rc"]
    state["test"]=test
    if not test["accepted"]:
        return {"phase":"execute","rc":test["rc"],"message":"linked compiler failed to execute"}
    test,_=invoke([sys.executable,root/"dev/tests/native_s39_cpp2_scalar_cli.py","--compiler",installed,
                   "--sysroot",install_root/"sysroot","--sdk-component","freestanding-runtime",
                   "--directory",output/"product-tests"],root/"dev",output/"product-tests")
    state["productTests"]=test
    checkpoint()
    if not test["accepted"]:
        return {"phase":"product-tests","rc":test["rc"],"message":"built-in Cpp2 regression failed"}
    return None

def write_receipt(out, receipt):
    p=out/"receipt.tmp"
    p.write_text(json.dumps(receipt,indent=2)+"\n",encoding="utf-8")
    p.replace(out/"receipt.json")

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--source-root",type=Path,required=True)
    p.add_argument("--compiler",type=Path,required=True)
    p.add_argument("--sysroot",type=Path,required=True)
    p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--sdk-component",choices=["freestanding-errno","freestanding-runtime"])
    p.add_argument("--stage",choices=STAGES,default="S40")
    p.add_argument("--jobs",type=int,choices=range(1,7),default=1)
    a=p.parse_args()
    if a.sdk_component is None:a.sdk_component="freestanding-runtime"
    if a.stage=="S40" and a.sdk_component!="freestanding-runtime":
        p.error("ordinary production self-bootstrap requires freestanding-runtime")
    root=a.source_root.resolve(strict=True);producer=a.compiler.resolve(strict=True)
    sysroot=a.sysroot.resolve(strict=True);out=a.directory.resolve()
    if out.is_relative_to(root) or out.is_relative_to(sysroot.parent) or out.exists():
        p.error("--directory must be a fresh dedicated output outside source and SDK")
    if not producer.is_file() or not sysroot.is_dir():p.error("real compiler and installed sysroot required")
    out.mkdir(parents=True)
    selected,manifest=inventory(root,out)
    for row in selected:row["sha256"]=sha256(row["source"])
    count=len(selected)
    r={"schema":SCHEMA,"stage":a.stage,"safety":STAGES[a.stage],"jobs":a.jobs,"status":"blocked","sourceRoot":str(root),"seedCompiler":str(producer),
       "seedSysroot":str(sysroot),"sdkComponent":a.sdk_component,"sourceCount":count,"sourceInventory":selected,"manifestQuery":manifest,
       "sourceBytes":sum(x["sourceBytes"] for x in selected),"generation1":blank_generation(count),
       "generation2":blank_generation(count),"blockedAt":None}
    def checkpoint():write_receipt(out,r)
    checkpoint()
    for number,generator in ((1,producer),(2,None)):
        g=r[f"generation{number}"]
        if generator is None:
            parent=r["generation1"]
            generator=Path(parent["installedDriver"])
            sysroot=Path(parent["installedSysroot"])
            try:
                changed=(sha256(generator)!=parent["binarySha256"] or
                         a.stage=="S40strict" and strict_sdk_digest(sysroot)!=parent["installedSdkSha256"])
            except INVALID:
                changed=True
            if changed:
                r["blockedAt"]={"generation":2,"phase":"identity","message":"N1 driver or SDK differs from linked product"}
                checkpoint()
                return 1
        blocked=run_generation(root,generator,sysroot,out/f"generation{number}",selected,g,checkpoint,a.sdk_component,stage=a.stage,jobs=a.jobs)
        if blocked:
            r["blockedAt"]={"generation":number,**blocked};checkpoint()
            print(json.dumps({"schema":SCHEMA,"stage":a.stage,"status":"blocked","sourceCount":count,"blockedAt":r["blockedAt"]}))
            return 1
    r["status"]="accepted"
    if a.stage=="S40strict" and not verify_strict_generations(r,root,out,selected):
        r.update(status="blocked",blockedAt={"generation":2,"phase":"identity",
                                          "message":"Strict generation replay failed"})
        checkpoint()
        return 1
    checkpoint();print(json.dumps({"schema":SCHEMA,"stage":a.stage,"status":"accepted","sourceCount":count}))
    return 0

if __name__=="__main__":
    raise SystemExit(main())
