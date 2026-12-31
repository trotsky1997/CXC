#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""True Native named module imports, real reusable provider BMIs and installed-SDK linkage."""
import argparse
from collections import Counter
import json
from pathlib import Path
import re
import struct
import subprocess
import tempfile
import time

PER_MODULE=256
IMPORTS=512
MODULES=(("alpha.trace","alpha"),("beta.trace","beta"))
TYPES=(("int","i32"),("unsigned int","u32"),("bool","bool"))

def provider_source(module,prefix,count=PER_MODULE):
    # A formerly reachable helper remains private in the true BMI model.
    lines=["export module "+module+";",
           f"static int {prefix}_hidden(int value) noexcept {{return value;}}"]
    for i in range(count):
        typ,_=TYPES[i%len(TYPES)]
        body=f"{prefix}_hidden(value)" if i==0 else "value"
        lines.append(f'export extern "C" {typ} {prefix}_{i:04d}({typ} value) noexcept {{return {body};}}')
    return "\n".join(lines)+"\n"

def importer_source():
    # Only actual import declarations supply these function names/types;
    # there are no manually written extern declarations or fake headers.
    lines=[f"import {MODULES[i%2][0]};" for i in range(IMPORTS)]
    lines.append("int main(){")
    for _,prefix in MODULES:
        for i in range(PER_MODULE):
            arg=str(i+7) if i%3==0 else str(i+7)+"u" if i%3==1 else ("true" if i%2 else "false")
            lines.append(f"if({prefix}_{i:04d}({arg})!={arg})return 1;")
    lines.append("return 42;}")
    return "\n".join(lines)+"\n"

def physical_imported_symbols(image,expected):
    assert image[:6]==b"\x7fELF\x02\x01"
    etype,machine,ver,_,_,shoff,_,_,_,_,stride,count,_=struct.unpack_from("<HHIQQQIHHHHHH",image,16)
    assert (etype,machine,ver,stride)==(1,62,1,64) and shoff+count*stride<=len(image)
    sh=[struct.unpack_from("<IIQQQQIIQQ",image,shoff+i*stride) for i in range(count)]
    def content(s):
        assert s[1]!=8 and s[4]+s[5]<=len(image)
        return image[s[4]:s[4]+s[5]]
    symtabs=[(i,s) for i,s in enumerate(sh) if s[1]==2]
    assert len(symtabs)==1
    si,s=symtabs[0];strings=content(sh[s[6]])
    def text(n):
        assert n<len(strings)
        end=strings.find(b"\0",n);assert end>=n
        return strings[n:end].decode("ascii")
    syms=[(text(n),info>>4,info&15,sec) for n,info,_,sec,_,_ in struct.iter_unpack("<IBBHQQ",content(s))]
    actual={n for n,b,_,sec in syms if b==1 and sec==0 and n in expected}
    assert actual==expected,(len(actual),len(expected),expected-actual)
    assert not any(n in ("alpha_hidden","beta_hidden") for n,_,_,_ in syms),"no private imported symbol"
    refs=Counter();symbol_types=Counter(k for n,b,k,sec in syms if n in expected and b==1 and sec==0)
    # Native Host ABI .o deliberately uses STT_NOTYPE for undefined
    # externals. Typed declarations are independently proven before that
    # representation; the physical record must match the exact known kind.
    assert symbol_types=={0:len(expected)},symbol_types
    all_relocs=0
    for sec in sh:
        if sec[1]!=4:continue
        assert sec[6]==si and 0<sec[7]<count and sec[9]==24 and sec[5]%24==0
        text_bytes=content(sh[sec[7]]) if sh[sec[7]][2]&4 else b""
        for off,info,addend in struct.iter_unpack("<QQq",content(sec)):
            i=info>>32;assert i<len(syms) and off<=sh[sec[7]][5]
            all_relocs+=1
            if syms[i][0] in expected:
                # Real x86-64 call rel32 displacement, not an actual
                # imported address/data relocation mislabeled as a call.
                kind=info&0xffffffff
                assert sh[sec[7]][2]&4 and 0<off and off+4<=len(text_bytes)
                assert text_bytes[off-1]==0xe8 and kind in (2,4) and addend==-4,(syms[i],off,kind,addend)
                refs[syms[i][0]]+=1
    assert set(refs)==expected and all(v>0 for v in refs.values())
    out={"objectBytes":len(image),"sections":count,"symbols":len(syms),"relocations":all_relocs,
        "importedUndefinedSymbols":len(actual),"importedSymbolTypes":dict(symbol_types),"importedRelocations":sum(refs.values())}
    print("actual importer ELF records "+json.dumps(out,sort_keys=True),flush=True)
    return out

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--sdk-root",type=Path,required=True)
    a=p.add_mutually_exclusive_group(required=True)
    a.add_argument("--strace",type=Path);a.add_argument("--without-process-audit",action="store_true")
    p.add_argument("--audit-log",type=Path);a=p.parse_args()
    root=a.sdk_root.resolve(strict=True);cxc=(root/"bin/cxc").resolve(strict=True);sysroot=(root/"sysroot").resolve(strict=True)
    tracer=a.strace.resolve(strict=True) if a.strace else None
    audit=a.audit_log.resolve() if a.audit_log else None
    if audit and not tracer:p.error("--audit-log requires --strace")
    if audit:audit.write_text("")
    observed={"native":0,"execute":0}
    with tempfile.TemporaryDirectory(prefix="cxc-s18-import-") as tmp:
        work=Path(tmp).resolve()
        def run(label,argv,expect=0,error=None,role="native"):
            trace=work/(label+".trace")
            cmd=[str(tracer),"-f","-qq","-yy","-s","512","-e",
                "trace=execve,execveat,open,openat,openat2,newfstatat,stat,statx,lstat,read,pread64,getdents64",
                "-o",str(trace),"--",*argv] if tracer else argv
            start=time.monotonic_ns()
            r=subprocess.run(cmd,cwd=work,capture_output=True,text=True,timeout=120)
            ns=time.monotonic_ns()-start
            if tracer:
                raw=trace.read_text()
                if audit:
                    with audit.open("a") as f:f.write(f"=== {label} role={role} ===\n{raw}\n")
                paths=[json.loads(v) for v in re.findall(r'execve\(("(?:[^"\\]|\\.)*"),',raw)]
                assert paths and "execveat(" not in raw and all(Path(q).resolve()==Path(argv[0]).resolve() for q in paths),(label,paths)
                observed[role]+=len(paths)
                # Real provider BMI opens/reads, separate from installed SDK
                # validation and dynamic-loader system library probes.
                if label=="actual-importer":
                    scoped=[s for s in raw.splitlines() if str(work) in s and ".bmi" in s]
                    for name in ("alpha.bmi","beta.bmi"):
                        assert any(name in s and re.search(r"\b(?:read|pread64)\(",s) for s in scoped),(name,scoped)
                    assert not any("getdents64(" in s for s in scoped),scoped
                    print("observed importer BMI file operations "+json.dumps({
                        "opens":sum(bool(re.search(r"\bopen(?:at2?)?\(",s)) for s in scoped),
                        "stats":sum(bool(re.search(r"\b(?:newfstatat|statx|stat|lstat)\(",s)) for s in scoped),
                        "reads":sum(bool(re.search(r"\b(?:read|pread64)\(",s)) for s in scoped),
                        "directory_scans":sum("getdents64(" in s for s in scoped),
                    },sort_keys=True),flush=True)
            if error:
                assert 0<r.returncode<126 and re.search(error,r.stderr,re.I),(label,r.returncode,r.stderr,r.stdout)
                print(label+" precise reject: "+next(s for s in r.stderr.splitlines() if re.search(error,s,re.I)),flush=True)
            else:assert r.returncode==expect,(label,r.returncode,r.stderr,r.stdout)
            print(f"{label}: rc={r.returncode} elapsed_ns={ns} role={role} exec_audit={'actual' if tracer else 'not-observed'}",flush=True)
            return r

        sdk=json.loads(run("same-sdk-inspect",[str(cxc),"sdk","inspect","--root",str(root),"--target","linux-x64","--json"]).stdout)
        assert sdk["accepted"] is True and sdk["driver"]==str(cxc) and sdk["sysroot"]==str(sysroot)
        assert sdk["work"]["headerFiles"]==10 and sdk["work"]["archiveMembers"]==2,sdk
        archive=Path(sdk["components"]["libraries"]["path"])
        print("actual same installed Native SDK "+json.dumps({"root":str(root),"work":sdk["work"],"archive":str(archive)},sort_keys=True),flush=True)
        base=[str(cxc),"--backend=native","--compile-device=cpu","--target=linux","--sysroot="+str(sysroot),"-O0"]
        profile=base+["-std=c++23"]
        provider_objects=[];provider_bmis={};expected=set()
        def produce(module,prefix,count=PER_MODULE,edition=23,source=None):
            src=prefix+".cppm";obj=prefix+".o";bmi=prefix+".bmi";facts=prefix+".json"
            (work/src).write_text(source if source is not None else provider_source(module,prefix,count))
            run("provider-"+prefix,base+[f"-std=c++{edition}","--strict","--module-provider="+module,
                "--module-bmi="+bmi,"--module-facts="+facts,"-c",src,"-o",obj])
            proof=json.loads((work/facts).read_text())
            assert proof["accepted"] and proof["validatedBmi"] and proof["validatedObject"],proof
            assert proof["module"]==module and proof["cxxEdition"]==edition and proof["exportedFunctions"]==count,proof
            assert proof["bmiBytes"]==(work/bmi).stat().st_size and proof["objectBytes"]==(work/obj).stat().st_size
            print("actual provider "+prefix+" "+json.dumps({k:v for k,v in proof.items() if k!="exportRecords"},sort_keys=True),flush=True)
            return obj,work/bmi,proof
        prov={}
        for module,prefix in MODULES:
            obj,bmi,proof=produce(module,prefix)
            provider_objects.append(obj);provider_bmis[module]=bmi;prov[module]=proof
            assert proof["privateFunctions"]==1 and proof["typedDeclarations"]==PER_MODULE+1
            expected.update(f"{prefix}_{i:04d}" for i in range(PER_MODULE))
        (work/"importer.cpp").write_text(importer_source())
        mappings=["--module-import="+n+"="+str(b) for n,b in provider_bmis.items()]
        result=run("actual-importer",profile+mappings+["--module-import-facts=importer.json","--stats","-c","importer.cpp","-o","importer.o"])
        facts=json.loads((work/"importer.json").read_text())
        assert facts["schema"]=="cxc.native-module-importer.v1" and facts["scope"]=="native-module-importer-v1"
        assert facts["accepted"] and facts["validatedBmis"] and facts["validatedObject"]
        assert facts["target"]=="linux-x64" and facts["cxxEdition"]==23 and facts["bodySafety"]=="unproved" and facts["safety"]=="ordinary-native",facts
        assert Path(facts["source"]).name=="importer.cpp" and Path(facts["object"]).name=="importer.o"
        assert facts["objectBytes"]==(work/"importer.o").stat().st_size
        assert (facts["importRequests"],facts["modulesLoaded"],facts["moduleReuses"])==(IMPORTS,2,IMPORTS-2),facts
        assert (facts["bmiRecordsRead"],facts["importedFunctions"],facts["typedBindings"],facts["importedCalls"])==(2*PER_MODULE,2*PER_MODULE,2*PER_MODULE,2*PER_MODULE),facts
        assert facts["bmiBytes"]==sum(b.stat().st_size for b in provider_bmis.values())
        assert facts["typedSignatureChecks"]==4*PER_MODULE and facts["visibleBindingChecks"]==2*PER_MODULE,facts
        assert facts["loweredImportSymbols"]==2*PER_MODULE,facts
        assert set(facts["importedSymbols"])==expected and len(facts["importedSymbols"])==len(expected)
        assert len(facts["modules"])==2
        for m in facts["modules"]:
            assert m["name"] in provider_bmis and Path(m["bmi"]).resolve()==provider_bmis[m["name"]]
            assert m["cxxEdition"]==23 and m["exportedFunctions"]==PER_MODULE and m["bmiBytes"]==provider_bmis[m["name"]].stat().st_size
        print("actual import proof "+json.dumps({k:v for k,v in facts.items() if k!="importedSymbols"},sort_keys=True),flush=True)
        for l in result.stderr.splitlines():
            if "stats" in l:print("actual producer "+l,flush=True)
        physical_imported_symbols((work/"importer.o").read_bytes(),expected)
        run("actual-native-link",base+["--linker=cxclinker","--emit-link-facts=link.json","importer.o",*provider_objects,"-o","import-client"])
        linked=json.loads((work/"link.json").read_text())["proof"]
        assert linked["accepted"] and linked["validatedInputs"] and linked["validatedImage"],linked
        assert linked["sdkRoot"]==str(root) and linked["sdkSysroot"]==str(sysroot) and linked["sdkRuntimeArchive"]==str(archive),linked
        assert linked["sdkRuntimeMembersDecoded"]==2 and linked["executableBytes"]==(work/"import-client").stat().st_size
        print("actual same SDK internal link "+json.dumps(linked,sort_keys=True),flush=True)
        run("actual-importer-execute",[str(work/"import-client")],expect=42,role="execute")

        # Reuse the actual prior importer outputs to prove failure transaction.
        old={n:(work/n).read_bytes() for n in ("importer.o","importer.json")}
        (work/"single.cpp").write_text("import alpha.trace;\nint main(){return alpha_0000(42);}\n")
        def reject(label,source,options,diagnostic):
            run(label,profile+options+["--module-import-facts=importer.json","-c",source,"-o","importer.o"],error=diagnostic)
            assert all((work/n).read_bytes()==data for n,data in old.items()),label
        alpha=mappings[0];beta=mappings[1]
        reject("missing-map","single.cpp",[beta],r"no explicit native module BMI mapping for alpha\.trace")
        reject("wrong-mapped-module","single.cpp",["--module-import=alpha.trace="+str(provider_bmis["beta.trace"])],
            r"native module BMI identity does not match import alpha\.trace")
        reject("missing-bmi","single.cpp",["--module-import=alpha.trace="+str(work/"absent.bmi")],
            r"single\.cpp:1:1: native module BMI is not a regular file")
        reject("duplicate-map","single.cpp",[alpha,"--module-import=alpha.trace="+str(provider_bmis["beta.trace"])],
            r"duplicate native module BMI mapping")
        # Actual explicit mapping resource cap is evaluated before opening a
        # BMI. These 33 valid logical names refer to the genuine staged BMI;
        # none are executed or claimed to be valid module mappings.
        over_budget=["--module-import=budget.m"+str(i)+"="+str(provider_bmis["alpha.trace"]) for i in range(33)]
        reject("mapping-budget","single.cpp",over_budget,r"native module importer mapping budget exceeded")
        original=provider_bmis["alpha.trace"].read_bytes()
        (work/"truncated.bmi").write_bytes(original[:8])
        reject("truncated-bmi","single.cpp",["--module-import=alpha.trace="+str(work/"truncated.bmi")],
            r"invalid native module BMI byte extent")
        wrong=bytearray(original);struct.pack_into("<I",wrong,12,2)
        (work/"wrong-target.bmi").write_bytes(wrong)
        reject("wrong-target-bmi","single.cpp",["--module-import=alpha.trace="+str(work/"wrong-target.bmi")],
            r"unsupported native module BMI target")
        _,edition_bmi,_=produce("edition.trace","edition",count=1,edition=26)
        (work/"edition-client.cpp").write_text("import edition.trace;\nint main(){return edition_0000(42);}\n")
        reject("wrong-edition-bmi","edition-client.cpp",["--module-import=edition.trace="+str(edition_bmi)],
            r"native module BMI edition does not match importer")
        (work/"private-client.cpp").write_text("import alpha.trace;\nint main(){return alpha_hidden(42);}\n")
        reject("private-name","private-client.cpp",[alpha],r"private-client\.cpp:2:19: undeclared function name")
        print(f"S18_NATIVE_MODULE_IMPORT_TRACE_PASS requests={IMPORTS} loaded=2 reuses={IMPORTS-2} "
              f"bindings={2*PER_MODULE} calls={2*PER_MODULE} runtime42=42 rejected=9 "
              f"exec_audit={'passed' if tracer else 'not-observed'} observed={json.dumps(observed,sort_keys=True)}",flush=True)

if __name__=="__main__":main()
