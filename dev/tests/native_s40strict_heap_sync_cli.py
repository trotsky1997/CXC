#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""S40strict G1 physical precondition on actual compiler_heap.cpp and installed SDK services."""
import argparse
from collections import Counter
import hashlib
import json
import os
from pathlib import Path
import re
import struct
import subprocess

ROOT=Path(__file__).resolve().parents[2]

def require(value,message):
    if not value:
        raise RuntimeError(message)

def load(path):
    return json.loads(path.read_text())

def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

def only(items):
    value,=items
    return value

def placement(work,app):
    """Test discovery independent of the linker. Production has the
    original placed sections. Neither route can derive a proof from the
    locator: the verifier still checks actual address operands and bodies.
    """
    image=(work/app).read_bytes()
    off=struct.unpack_from("<Q",image,32)[0]
    count=struct.unpack_from("<H",image,56)[0]
    loads=[struct.unpack_from("<IIQQQQQQ",image,off+56*i) for i in range(count)]
    _,_,start,address,_,length,_,_=only(p for p in loads if p[:2]==(1,5))
    bias=address-start
    end=start+length
    def text(obj):
        raw=(work/obj).read_bytes()
        offset=struct.unpack_from("<Q",raw,40)[0]
        count=struct.unpack_from("<H",raw,60)[0]
        sections=[struct.unpack_from("<IIQQQQIIQQ",raw,offset+64*i) for i in range(count)]
        idx=only(i for i,s in enumerate(sections) if s[1:3]==(1,6))
        rela=only(s for s in sections if s[1]==4 and s[7]==idx)
        symbols=sections[rela[6]]
        refs={}
        first=sections[idx][5]
        for where,info,addend in struct.iter_unpack("<QQq",raw[rela[4]:rela[4]+rela[5]]):
            first=min(first,where)
            if info&0xffffffff==2:
                _,_,_,sec,_,size=struct.unpack_from("<IBBHQQ",raw,symbols[4]+24*(info>>32))
                refs.setdefault((sections[sec][1],size),[]).append((where,addend))
        anchor=raw[sections[idx][4]:sections[idx][4]+first]
        base=image.find(anchor,start,end)
        require(len(anchor)>=16 and base>=start and image.find(anchor,base+1,end)<0,"ambiguous text placement "+obj)
        def locations(fields):
            return {base+bias+w+struct.unpack_from("<i",image,base+w)[0]-a for w,a in fields}
        return base+bias,{k:only(locations(v)) for k,v in refs.items()}
    heap,targets=text("heap.obj")
    sync,_=text("sync.obj")
    host,_=text("host.obj")
    return heap,sync,host,targets[(8,384)],targets[(1,128)],bias

def arguments(work,app):
    return ["heap.obj","sync.obj","host.obj",app,*map(str,placement(work,app))]


def calls(path):
    pending={}
    for line in path.read_text().splitlines():
        if not line.strip():
            continue
        thread,body=line.split(None,1)
        if body.endswith(" <unfinished ...>"):
            require(thread not in pending,"duplicate unfinished syscall")
            pending[thread]=body.removesuffix(" <unfinished ...>")
            continue
        if body.startswith("<... "):
            name,tail=body[5:].split(" resumed>",1)
            prefix=pending.pop(thread)
            require(prefix.startswith(name+"("),"mismatched resumed syscall")
            body=prefix+tail
        yield thread,body
    require(not pending,"unfinished syscall at trace end")


def observe(trace,buckets,*,threaded=False,pages=False,oom_length=0):
    waits=Counter()
    wakes=Counter()
    results=Counter()
    workers=set()
    maps=Counter()
    drops=Counter()
    failures=0
    for tid,line in calls(trace):
        futex=re.match(r"futex\((0x[0-9a-f]+), (.*)\)\s+= (.*)",line)
        if futex and buckets<=int(futex[1],16)<buckets+16*24:
            slot,residue=divmod(int(futex[1],16)-buckets,24)
            require(not residue and 0<=slot<16,"futex outside bucket state")
            workers.add(tid)
            rc=futex[3].split()
            if futex[2]=="FUTEX_WAIT_PRIVATE, 2, NULL":
                require(rc[0]=="0" or rc[0]=="-1" and rc[1] in ("EINTR","EAGAIN"),"unexpected wait result")
                results["wait-"+(rc[1] if rc[0]=="-1" else "resumed")]+=1
                waits[slot]+=1
            else:
                require(futex[2]=="FUTEX_WAKE_PRIVATE, 1" and rc[0] in ("0","1"),"unexpected wake")
                results["wake-"+rc[0]]+=1
                wakes[slot]+=1
        alloc=re.match(r"mmap\([^,]+, (\d+), (.*)\)\s+= (.*)",line)
        if alloc and int(alloc[1]) in (65511,oom_length):
            access,flags,fd,offset=alloc[2].split(", ")
            require(access=="PROT_READ|PROT_WRITE" and fd=="-1" and offset=="0" and
                    set(flags.split("|")) in ({"MAP_PRIVATE","MAP_ANONYMOUS"},
                        {"MAP_PRIVATE","MAP_ANONYMOUS","MAP_FIXED_NOREPLACE"}),"wrong page permission or source")
            if alloc[3].startswith("-1 ENOMEM"):
                require(int(alloc[1])==oom_length,"unexpected mapping failure")
                failures+=1
            else:
                require(int(alloc[1])==65511 and alloc[3].startswith("0x"),"wrong mapping extent")
                maps[int(alloc[3],16)]+=1
        release=re.match(r"munmap\((0x[0-9a-f]+), 65511\)\s+= (.*)",line)
        if release:
            require(release[2]=="0","page release failed")
            drops[int(release[1],16)]+=1
    if threaded:
        require(waits and wakes and waits.keys()<=wakes.keys() and len(workers)>1,
                "contention was not observed on the actual state words")
    if pages:
        require(drops and drops<=maps and 0<sum(maps.values())-sum(drops.values())<=16,
                "inconsistent backing page ranges")
    require(failures==(2 if oom_length else 0),"expected two physical ENOMEM calls")
    return {"wait":dict(waits),"wake":dict(wakes),"outcomes":dict(results),"threads":len(workers),
            "pageMappings":sum(maps.values()),"pageReleases":sum(drops.values()),
            "failedMappings":failures,"failureBytes":oom_length,"sha256":digest(trace)}


def summarize(work):
    proof=load(work/"link.json")["proof"]
    small=load(work/"page-link.json")["proof"]
    for row in (proof,small):
        require(row["accepted"] is row["validatedImage"] is row["validatedInputs"] is True and
                row["sdkStdioMembersSelected"]>=2 and row["sdkCstdlibMembersSelected"]==0 and
                row["sdkStdioArchive"]==proof["sdkStdioArchive"] and not row.get("sharedLibraries"),
                "stock or external provider was selected")
    require(proof["runtimeWorkerLease"] and proof["runtimeThreadStateTls"] and
            proof["runtimeMappedAllocation"] and proof["sdkMemoryMembersSelected"]==1,
            "missing worker, TLS or C++ allocation service")
    dep=load(work/"heap.dep")
    require(dep["accepted"] is dep["complete"] is True and dep["safety"]=="ordinary-native" and
            dep["objectBytes"]==(work/"heap.obj").stat().st_size,"unexpected heap evidence")
    findings={}
    for role in ("heap","sync","host"):
        stem="strict."+role
        rows=[json.loads(x) for x in (work/(stem+".jsonl")).read_text().splitlines()]
        diag=load(work/(stem+".diag"))
        require(rows[0]["kind"]=="policy" and rows[-1]["kind"]=="summary" and
                rows[-1]["accepted"] is diag["accepted"] is False and not rows[-1]["objectBytes"] and
                not (work/(stem+".obj")).exists() and
                diag["diagnosticCount"]==rows[-1]["errors"]==len(rows)-2 and
                all(x["kind"]=="diagnostic" for x in rows[1:-1]) and rows[-1]["errors"]>0,
                "Strict coverage changed; inspect the new result before extending the probe")
        findings[role]={"errors":rows[-1]["errors"],"first":rows[1]}
    empty=json.loads((work/"system.jsonl").read_text().splitlines()[-1])
    require(empty["accepted"] is empty["emptyTranslationUnit"] is empty["emptyLowIR"] is
            empty["emptyObject"] is True and empty["functions"]==0,"system ABI must not define private heap")
    observed={}
    for item in ("page","hand"):
        app=item+".app"
        p=placement(work,app)
        require((work/(item+".verify.rc")).read_text().strip()=="42","C++ physical verification failed")
        observed[item]={"imageSha256":digest(work/app),"placement":dict(zip(
            ("heap","sync","host","buckets","sizes","textBias"),p)),
            "validation":(work/(item+".verify.log")).read_text().strip()}
    bucket=observed["hand"]["placement"]["buckets"]
    small_bucket=observed["page"]["placement"]["buckets"]
    require((work/"status").read_text().strip()=="normal=42 limit=42","runtime refusals")
    traces={}
    for label,where,name,opts in (
        ("contention",bucket,"hand-back",dict(threaded=True,pages=True)),
        ("pageFailure",small_bucket,"page",dict(pages=True,oom_length=65511)),
        ("growFailure",bucket,"hand-oom",dict(oom_length=268435511))):
        rc={"hand-back":"trace-back","page":"page","hand-oom":"oom"}[name]
        require((work/(rc+".exit")).read_text().strip()=="42","trace failed "+name)
        traces[label]=observe(work/(name+".trace"),where,**opts)
    if (work/"hand.trace").exists():
        require((work/"trace.exit").read_text().strip()=="42","secondary trace failed")
        traces["futexOnly"]=observe(work/"hand.trace",bucket,threaded=True)
    return {"scope":"compiler-page-sync-physical-v1","strictTuAccepted":False,
            "ordinaryObjects":{name:digest(work/(name+".obj")) for name in ("heap","sync","host")},
            "strictFindings":findings,"systemAbiEmpty":True,"images":observed,"traces":traces}


def produce(args,work):
    driver=args.compiler.resolve(strict=True)
    sdk=driver.parent.parent
    stdio=sdk/"sysroot/usr/lib/cxc/freestanding-stdio/libcxrt-stdio.a"
    env={**os.environ,"LC_ALL":"C","NO_COLOR":"1"}
    actions=[]
    def run(label,argv,expected=0):
        argv=[str(x) for x in argv]
        result=subprocess.run(argv,cwd=work,capture_output=True,timeout=120,env=env)
        (work/(label+".log")).write_bytes(result.stdout)
        (work/(label+".err")).write_bytes(result.stderr)
        (work/(label+".rc")).write_text(str(result.returncode)+"\n")
        actions.append({"label":label,"argv":argv,"exitCode":result.returncode})
        (work/"actions.json").write_text(json.dumps(actions,indent=2)+"\n")
        require(result.returncode==expected if expected is not None else result.returncode>0,
                f"{label} exit {result.returncode} {result.stderr[:240]!r}")
        return result
    base=([args.runner.resolve(strict=True)] if args.runner else [])+[driver,"--backend=native",
          "--target=linux","--compile-device=cpu","-std=c++29",f"--sysroot={sdk/'sysroot'}",
          "--sdk-component=freestanding-runtime","-nostdinc","-nostdinc++","-ffreestanding","-O0",
          "-fno-strict-aliasing",f"-I{ROOT/'dev/src'}"]
    def compile_unit(name,path,*flags,refuse=False):
        run(name,[*base,*flags,f"--diagnostic-facts={name}.diag",f"--dependency-facts={name}.dep",
             "-c",ROOT/path,"-o",name+".obj"],None if refuse else 0)
    def link(name,facts,*objects):
        run(name+"-link",[*base,"--linker=cxclinker","--link-facts",facts,
             *[x+".obj" for x in objects],"-o",name+".app"])
        report=load(work/facts)["proof"]
        require(report["validatedInputs"] is report["validatedImage"] is report["accepted"] is True and
                Path(report["sdkStdioArchive"]).resolve(strict=True)==stdio.resolve(strict=True),
                "unverified image or wrong stdio archive")
    archive=digest(stdio)
    producer=digest(driver)
    heap="dev/src/support/memory/compiler_heap.cpp"
    for member in ("sync.obj","host.obj"):
        raw=run("extract-"+member,["ar","p",stdio,member]).stdout
        require(raw.startswith(b"\x7fELF"),"missing SDK provider")
        (work/member).write_bytes(raw)
    compile_unit("heap",heap)
    compile_unit("hand","dev/tests/fixtures/native_compiler_heap/main.cpp","-DCX_TEST_STANDALONE_HEAP=1")
    compile_unit("page","dev/tests/native_s40strict_page_failure.cpp")
    link("hand","link.json","hand","heap")
    link("page","page-link.json","page","heap")
    for name,path in (("heap",heap),("sync","sdk/runtime/sync.cpp"),("host","sdk/runtime/host.cpp")):
        compile_unit("strict."+name,path,"--strict",f"--safety-report=strict.{name}.jsonl",refuse=True)
    compile_unit("system",heap,"--strict","--safety-report=system.jsonl","-D__CX_NATIVE_SYSTEM_ABI__=1")
    compile_unit("elf","dev/src/native/object/elf_object_reader.cpp")
    compile_unit("model","dev/src/native/object/object_file.cpp")
    compile_unit("checker","dev/tests/native_strict_heap_sync.cpp")
    compile_unit("test","dev/tests/native_s40strict_heap_sync_unit.cpp")
    link("verifier","verifier-link.json","test","checker","elf","model")
    for img in ("hand","page"):
        run(img+".verify",["./verifier.app",*arguments(work,img+".app")],42)
    run("normal",["./hand.app"],42)
    run("limit",["./hand.app","h"],42)
    (work/"status").write_text("normal=42 limit=42\n")
    # Trace directly on Linux. Tracing a container launcher would measure
    # the launcher's allocator. The runner is used only for the compiler.
    limit=["prlimit",f"--data={args.data_limit}:{args.data_limit}","--"]
    for label,name,command in (("trace-back","hand-back",["./hand.app"]),
                               ("page-pressure","page",[*limit,"./page.app"]),
                               ("oom","hand-oom",[*limit,"./hand.app","p"])):
        result=run(label,["strace","-f","-qq","-e","signal=none","-e","trace=mmap,munmap,futex",
                          "-o",name+".trace",*command],42)
        rc="page" if label=="page-pressure" else label
        (work/(rc+".exit")).write_text(str(result.returncode)+"\n")
    require(archive==digest(stdio) and producer==digest(driver),"input drift")
    (work/"producer.json").write_text(json.dumps({"compiler":str(driver),"sha256":producer,
        "stdio":str(stdio),"archiveSha256":archive},indent=2)+"\n")


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path)
    p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--runner",type=Path,help="compiler-only launcher, using identical absolute paths")
    p.add_argument("--data-limit",type=int,help="Linux RLIMIT_DATA allowing startup and disallowing +256 MiB")
    p.add_argument("--archive",action="store_true",help="only inspect archived counters and traces; do not execute")
    args=p.parse_args()
    work=args.directory.resolve()
    if not args.archive:
        if not args.compiler or not args.data_limit or args.data_limit<1:
            p.error("--compiler and a positive --data-limit are required")
        work.mkdir(parents=True,exist_ok=False)
        produce(args,work)
    result=summarize(work)
    raw=json.dumps(result,indent=2)+"\n"
    if args.archive:
        print(raw,end="")
    else:
        (work/"observation.json").write_text(raw)
        print("G1 heap synchronization and mapped-page physical checks passed. Full Strict remains open.")

if __name__=="__main__":
    main()
