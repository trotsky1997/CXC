#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
import argparse,json,re,subprocess,time
from pathlib import Path
from native_elf_text_observer import executable_text
p=argparse.ArgumentParser();p.add_argument("--root",type=Path,required=True);p.add_argument("--directory",type=Path,required=True)
p.add_argument("--resume-main",type=Path)
a=p.parse_args();root=a.root.resolve(strict=True);d=a.directory.resolve();d.mkdir(parents=True,exist_ok=False)
src=Path(__file__).resolve().parent/"fixtures/native_thread_static_guard"
base=[root/"bin/cxc","--backend=native","--target=linux","--compile-device=cpu","-std=c++23","--sysroot="+str(root/"sysroot"),"-O0","-nostdinc","-nostdinc++"]
seen={}
def save(): (d/"observations.json").write_text(json.dumps(seen,indent=2)+"\n")
def run(name,args,expected=0):
    argv=list(map(str,args));start=time.monotonic_ns();r=subprocess.run(argv,cwd=d,capture_output=True,timeout=120)
    seen[name]={"argv":argv,"rc":r.returncode,"elapsedNs":time.monotonic_ns()-start}
    (d/(name+".stdout")).write_bytes(r.stdout);(d/(name+".stderr")).write_bytes(r.stderr);save()
    assert r.returncode==expected,(name,r.returncode,r.stderr)
    return r.stdout.decode(errors="replace")
for label,expected in (("main",42),("reentrant",134),("unowned_release",134),("invalid_state",134)):
    if label=="main" and a.resume_main:
        prior=a.resume_main.resolve(strict=True)
        prev=json.loads((prior/"observations.json").read_text())
        observed=prev["main-compile"]
        assert observed["rc"]==0 and "main-link" not in prev and "main-target" not in prev
        assert observed["argv"][0]==str(root/"bin/cxc") and "--sysroot="+str(root/"sysroot") in observed["argv"]
        assert str(src/"main.cpp") in observed["argv"] and "-c" in observed["argv"]
        obj=prior/"main.obj";dep=prior/"main.dependencies.json";compile_facts=prior/"main.compile-facts.json"
        seen["main-retained"]={"sourceReceipt":str(prior),"objectBytes":obj.stat().st_size};save()
        row="main-retained"
    else:
        obj=d/(label+".obj");dep=d/(label+".dependencies.json");diag=d/(label+".diagnostics.json")
        # The standalone textual LowIR route is not the Course object
        # route. Ask the actual -c action for its own LowIR analysis sidecar.
        compile_facts=d/(label+".compile-facts.json")
        extra=["--compile-facts",compile_facts] if label=="main" else []
        run(label+"-compile",[*base,*extra,"--dependency-facts="+str(dep),"--diagnostic-facts="+str(diag),"-c",src/(label+".cpp"),"-o",obj])
        row=label+"-compile"
    if label=="main":
        facts=json.loads(compile_facts.read_text())
        assert facts["factsSchema"]=="cxc.lowir-facts.v1" and facts["ok"]
        assert Path(facts["input"]).resolve()==(src/"main.cpp").resolve()
        f=[v for v in facts["functions"] if v["objectName"]=="_ZL10real_localv"]
        assert len(f)==1,f
        f=f[0]
        # Atomic order collector exhaustively enumerates instructions,
        # independently of whole-program lifetime/liveness analyses.
        # Preserve aggregate incompleteness; never call this Strict.
        for key in ("cfg","types","useDef","pointerOrigins"):
            assert f[key]["status"]=="computed",f[key]
        accesses=f["atomicOrders"]
        assert accesses==[{"instruction":1,"opcode":5,"order":2,"effect":0}],accesses
        assert any(x["definition"]==1 and x["index"]==1 and x["kind"]=="i8" and x["byteWidth"]==1
                   for x in f["types"]["rows"] if x["source"]=="temporary")
        assert {"value":0,"instruction":1,"definition":0,"definitionKind":"instruction"} in f["useDef"]["uses"]
        guard=[x for x in f["pointerOrigins"]["rows"] if x["temp"] in (0,3,9,10)]
        assert len(guard)==4 and all(not x["unknown"] and x["origins"]==[{"kind":"global","id":7}] for x in guard),guard
        seen[row].update(actualGuardAcquire=accesses,actualGuardOrigin=guard,wholeCompileFactsComplete=facts["complete"],
                         nativeStrictLifetimeStatus=f["nativeStrictLifetime"]["status"])
        save()
        physical_object=run("main-object-physical",["objdump","-dr",obj])
        body=re.search(r"(?ms)^[0-9a-f]+ <_ZL10real_localv>:\n(.*?)(?=^[0-9a-f]+ <[^>]+>:\n|\Z)",physical_object)
        assert body,physical_object
        code=body[1]
        byte_load=re.search(r"\bmovsbq\b[^\n]*\n(?:[ \t]*[0-9a-f]+:[ \t]+[0-9a-f]{2}[ \t]*\n)?[ \t]*[0-9a-f]+:[ \t]*R_X86_64_PC32\s+_ZGVZL10real_localvE5value",code)
        acquire=code.find("__cxa_guard_acquire")
        assert byte_load and acquire>byte_load.start() and re.search(r"\bj(?:e|ne|z|nz)\b",code[byte_load.start():acquire]),code
        assert code.count("R_X86_64_PC32\t_ZGVZL10real_localvE5value")==4 and "__cxa_guard_abort" in code and "__cxa_guard_release" in code,code
        syms=run("main-symbol-physical",["readelf","-Ws",obj])
        assert re.search(r"\b8\s+OBJECT\s+LOCAL\s+DEFAULT\s+\d+\s+_ZGVZL10real_localvE5value\b",syms),syms
    fact=json.loads(dep.read_text());assert fact["accepted"] and fact["complete"] and fact["objectBytes"]==obj.stat().st_size
    seen[row]["objectBytes"]=obj.stat().st_size;save()
    exe=d/(label+".app");link=d/(label+".link.json")
    run(label+"-link",[*base,"--linker=cxclinker","--link-facts",link,obj,"-o",exe])
    proof=json.loads(link.read_text())["proof"]
    assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"] and proof["runtimeMappedAllocation"]
    seen[label+"-link"]["proof"]=proof;save()
    if label=="main":
        raw,address,extent=executable_text(exe,proof,d,label)
        text=run("main-physical",["objdump","-D","-b","binary","-m","i386:x86-64","--adjust-vma="+hex(address),raw])
        seen["main-physical"]["physicalText"]=extent;save()
        assert re.search(r"lock\s+cmpxchg",text),text
    trace=d/(label+".trace")
    run(label+"-target",["strace","-qq","-e","trace=futex,gettid","-o",trace,exe],expected)
    lines=trace.read_text().splitlines()
    wakes=[x for x in lines if "FUTEX_WAKE_PRIVATE" in x]
    waits=[x for x in lines if "FUTEX_WAIT_PRIVATE" in x]
    assert not waits
    if label=="main": assert len(wakes)==4 and all(re.search(r"= 0$",x) for x in wakes),lines
    else: assert not wakes,lines
    seen[label+"-target"].update(wakes=len(wakes),waits=len(waits),gettid=sum(x.startswith("gettid(") for x in lines));save()
print("S40 actual same-thread owner guard/CAS/abort/retry/futex wake PASS; no contended worker wait claim")
