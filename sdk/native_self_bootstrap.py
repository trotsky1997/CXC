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

def record_digest(value):
    wire=json.dumps(value,sort_keys=True,separators=(",",":"),ensure_ascii=True,allow_nan=False)
    return hashlib.sha256(wire.encode()).hexdigest()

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

def compile_command(base,root,item,directory,strict):
    cmd=[*base,"-O0","-fno-strict-aliasing",f"-I{root/'dev/src'}",*item["flags"]]
    if strict:
        cmd.extend(["--strict",f"--safety-report={directory/'safety.jsonl'}"])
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



def inline_constant_elf(stream,sections,proof):
    """Bind scalar and mask claims to the actual, bounded ET_REL tables."""
    try:
        return _constant_elf(stream,sections,proof)
    except (KeyError,TypeError,ValueError,OverflowError,OSError,struct.error):
        return False

def _constant_elf(stream,sections,proof):
    wanted={}
    masks=0
    for key,width in (("inlineConstants",4),("privateMasks",8),("inlineTags",1)):
        values=proof.get(key,[])
        count=proof.get(key+"Verified",0)
        if (not isinstance(values,list) or type(count) is not int or count!=len(values) or count>4096 or
                (key in proof)!=(key+"Verified" in proof)):
            return False
        if width==8:
            masks=count
        for row in values:
            if not isinstance(row,dict) or set(row)!={"name","bits"}:
                return False
            name,bits=row["name"],row["bits"]
            if (type(bits) is not int or not 0<=bits<1<<(width*8) or not isinstance(name,str)
                    or not name or "\0" in name or len(name)>1024):
                return False
            name=name.encode("utf-8")
            if name in wanted or len(name)>1024 or (width==1 and bits!=0):
                return False
            wanted[name]=(width,bits)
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
    groups={}
    seen=set()
    private=0
    slots=set()
    for idx,(name,info,other,section,addr,n) in enumerate(struct.iter_unpack("<IBBHQQ",symbols)):
        if (section>=nsec and section not in (0xfff1,0xfff2)) or (idx<first_global)!=(info>>4==0):
            return False
        key=string(names,name)
        if key not in wanted:
            # Omission of the entire list must not hide a real object.
            if info==0x21 or (info&15==1 and 0<section<nsec and
                               sections[section][1]==1 and sections[section][2]&7==2):
                return False
            continue
        width,bits=wanted[key]
        if (key in seen or other or not 0<section<nsec or n!=width or
                info!=(0x01 if width==8 else 0x21)):
            return False
        seen.add(key)
        _,kind,flags,address,off,extent,link,extra,align,entry=sections[section]
        if (section_names[section]!=b".rodata" or kind!=1 or address or link or extra or entry or
                align!=(16 if width==1 else width) or off%align):
            return False
        if width!=8:  # STB_WEAK / STT_OBJECT, SHF_ALLOC | SHF_GROUP
            if section in groups or addr or extent!=width or flags!=0x202:
                return False
            groups[section]=idx
        else:  # STB_LOCAL / STT_OBJECT, one pool with disjoint full-width slots
            if (private not in (0,section) or flags!=2 or extent!=8*masks or addr%8 or
                    addr>=extent or addr in slots):
                return False
            slots.add(addr)
            private=section
        if read(off+addr,width)!=bits.to_bytes(width,"little"):
            return False
    if len(seen)!=len(wanted):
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
    return owned==set(groups) and _pair_machine_elf(sections,symbols,read,proof)


def physical_elf(path,proof,*,executable=False):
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
            constants={"inlineConstants","inlineConstantsVerified","privateMasks","privateMasksVerified",
                       "inlineTags","inlineTagsVerified"}
            return not constants.intersection(proof) and checked_pair_evidence(proof) and empty_elf(stream,h,size)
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
        return symbols and 0<proof["machineCodeBytes"]<=text and inline_constant_elf(stream,sections,proof)

def strict_safety(path):
    rows=strict_json(path,lines=True)
    # Each production command has exactly one TU. Grouped discharge and
    # provisional runtime-obligation modes require distinct command proofs.
    if len(rows)!=2 or rows[0]["kind"]!="policy" or rows[1]["kind"]!="summary":
        raise ValueError("expected one Strict policy and one summary")
    return rows[0],rows[1]

def checked_evidence(policy,s,diag,dep,source,obj):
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
            s["objectBytes"]!=obj.stat().st_size or not physical_elf(obj,s)):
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
    elif (s["functions"]!=s["initializedFunctions"] or s["sourceFunctionsChecked"]!=s["functions"]+s["constantOnlyFunctions"]+unused or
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

def verify_strict_object(action,object_path,identity,seen,expected=None):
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
        if (not identity_matches(action,identity) or output.name!="generation"+str(identity["generation"]) or
                not process_matches(action,compile_command(base,root,item,directory,True),root/"dev",directory/"compile")):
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
        return (checked_evidence(*safety,diag,dep,action["source"],object_path) and
                physical_inputs(dep,root,sysroot,action["sourceSha256"],{} if seen is None else seen))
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
    obj=directory/"unit.obj"
    safety=directory/"safety.jsonl"
    diagnostic=directory/"diagnostics.json"
    dependency=directory/"dependencies.json"
    action,_=invoke(compile_command(base,root,item,directory,identity is not None),root/"dev",directory/"compile")
    action.update(id=item["id"],source=item["source"],sourceSha256=item["sha256"],object=str(obj),
                  diagnosticFacts=str(diagnostic),dependencyFacts=str(dependency),
                  objectBytes=obj.stat().st_size if obj.is_file() and not obj.is_symlink() else 0)
    if identity is not None:
        # Keep the (large) policy and summary in one raw JSONL file. Digest
        # the exact bytes, including whitespace, before accepting the row.
        action.update(identity,safetyReport=str(safety),accepted=False)
        if action["rc"]==0:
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

def checked_strict_actions(root,output,inventory,state,identity):
    """Authenticate the ordered, complete observed set before linking and on replay."""
    seen={}
    if (not inventory or len(state["actions"])!=len(inventory) or
            state["attempted"]!=len(inventory) or state["accepted"]!=len(inventory) or state["notAttempted"]!=0 or
            any(state[k]!=identity[k] for k in STRICT_IDS)):
        raise ValueError("Strict generation or action count differs")
    for action,item in zip(state["actions"],inventory):
        directory=output/"objects"/item["id"]
        if (action["accepted"] is not True or action["id"]!=item["id"] or
                action["source"]!=item["source"] or action["sourceSha256"]!=item["sha256"] or
                action["cwd"]!=str(root/"dev") or action["object"]!=str(directory/"unit.obj") or
                not verify_strict_object(action,directory/"unit.obj",identity,seen)):
            raise ValueError("Strict object or report changed: "+item["id"])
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
    def compile_unit(item):
        return compile_native_unit(root,base,output,item,identity=identity,seen=observed)

    # Parallel compiles publish in authoritative Make order. Every failure
    # remains visible and prevents the link, even in the last worker.
    first_error=None
    with ThreadPoolExecutor(max_workers=jobs) as pool:
        for action in pool.map(compile_unit,source_inventory):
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
