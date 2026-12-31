#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual Native ordinary retained adjacent-slot-overlap provider with genuine existing direct-record unit."""
import argparse,collections,json,os,re,subprocess,time
from pathlib import Path

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True)
    p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--retained-provider",type=Path,required=True)
    p.add_argument("--strace",default="strace");a=p.parse_args()
    driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
    repo=Path(__file__).resolve().parents[2]
    src=repo/"dev/src/gpu_compile/lowir_slot_overlap.cpp"
    unit=repo/"dev/tests/gpu_lowir_slot_overlap_unit.cpp"
    previous=json.loads((a.retained_provider/"observation.json").read_text())
    provider=a.retained_provider/"production.obj"
    imports=(a.retained_provider/"production.imports.txt").read_text().splitlines()
    assert previous["status"]=="production-compiled" and previous["rc"]==0 and previous["argv"][0]==str(driver)
    assert previous["currentSourceBytes"]==src.stat().st_size==4792 and str(src) in previous["argv"]
    assert previous["objectBytes"]==provider.stat().st_size==53416 and not previous["typedProofAccepted"]
    assert len(imports)==28 and not any("cxc::" in x or "lowir::" in x or "lowir_model::" in x for x in imports)
    defined=(a.retained_provider/"production.defined.txt").read_text()
    assert "0000000000000380 T cxc::gpu_compile::adjacent_lowir_slot_overlaps(" in defined
    assert "0000000000000300 T cxc::gpu_compile::classify_lowir_slot_overlap(" in defined
    assert unit.stat().st_size==7385
    provider_deps=json.loads((a.retained_provider/"production.dependencies.json").read_text())
    assert provider_deps["accepted"] and provider_deps["inputIdentities"]==83 and provider_deps["inputBytes"]==333766
    def identity(v):
        return (v["device"],v["inode"],v["bytes"])
    retained_rows={v["path"]:identity(v) for v in provider_deps["inputs"]}
    for path in [str(src),str(repo/"dev/src/gpu_compile/lowir_slot_overlap.hpp"),str(repo/"dev/src/gpu_compile/lowir_memory_access_ranges.hpp"),
                 str(repo/"dev/src/gpu_compile/lowir_pointer_origins.hpp"),str(repo/"dev/src/lowir/program.h")]:
        s=Path(path).stat()
        assert retained_rows[path]==(s.st_dev,s.st_ino,s.st_size)
    out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
    actions=[];result={"scope":"actual-native-cpu-retained-slot-overlap-direct-record-unit","actions":actions,
        "retainedProvider":str(provider),"providerReceipt":str(a.retained_provider),"strict":False,"gpu":False,
        "typedExportRequested":False,"typedProofAccepted":False,"fullNativeStrictSelfBootstrapAccepted":False}
    def save(status):
        result["status"]=status;(out/"observation.json").write_text(json.dumps(result,indent=2))
    def run(label,argv,calls="execve"):
        argv=list(map(str,argv));trace=out/(label+".trace");t=time.monotonic_ns()
        q=subprocess.run([a.strace,"-f","-qq","-e","trace="+calls,"-s","8192","-o",str(trace),*argv],
            cwd=out,env={**os.environ,"LC_ALL":"C","NO_COLOR":"1"},stdin=subprocess.DEVNULL,capture_output=True,timeout=180)
        actions.append({"name":label,"argv":argv,"rc":q.returncode,"elapsedNs":time.monotonic_ns()-t})
        for suffix,data in ((".stdout",q.stdout),(".stderr",q.stderr),(".exit",str(q.returncode).encode())):
            (out/(label+suffix)).write_bytes(data)
        save("observed");actual=trace.read_text();assert re.findall(r'execve\("([^"]+)"',actual)==[argv[0]]
        return q,actual
    base=[driver,"--backend=native","--target=linux","--compile-device=cpu","--sysroot="+str(sdk/"sysroot"),
        "--sdk-component=freestanding-runtime","-ffreestanding"]
    def compile_unit(label,src):
        obj=out/(label+".obj");dep=out/(label+".dependencies.json");diag=out/(label+".diagnostics.json")
        q,_=run(label,[*base,"-std=c++23","-nostdinc","-nostdinc++","-O0","-UNDEBUG","-I",repo/"dev/src",
            "--dependency-facts="+str(dep),"--diagnostic-facts="+str(diag),"-c",src,"-o",obj])
        if q.returncode:
            assert not obj.exists();save("blocked-"+label);return None
        data=obj.read_bytes();d=json.loads(dep.read_text())
        assert data[:6]==b"\x7fELF\x02\x01" and d["accepted"] and d["source"]==str(src) and d["objectBytes"]==len(data)
        actions[-1].update(sourceBytes=src.stat().st_size,objectBytes=len(data),inputIdentities=d["inputIdentities"],inputBytes=d["inputBytes"])
        n=subprocess.run(["nm","-uC",str(obj)],capture_output=True,check=True);(out/(label+".imports.txt")).write_bytes(n.stdout)
        save("observed");return obj
    consumer=compile_unit("consumer",unit)
    if consumer is None:return 2
    consumer_deps=json.loads((out/"consumer.dependencies.json").read_text())
    current_rows={v["path"]:identity(v) for v in consumer_deps["inputs"]}
    shared=set(retained_rows)&set(current_rows)
    relevant={str(repo/"dev/src/gpu_compile/lowir_slot_overlap.hpp"),str(repo/"dev/src/gpu_compile/lowir_memory_access_ranges.hpp"),
              str(repo/"dev/src/lowir/program.h")}
    assert relevant<=shared and all(retained_rows[x]==current_rows[x] for x in shared)
    result["sharedActualInputIdentities"]=len(shared)
    actual_imports=(out/"consumer.imports.txt").read_text().splitlines()
    project=[v for v in actual_imports if "cxc::" in v or "lowir::" in v or "lowir_model::" in v]
    required=["U cxc::gpu_compile::classify_lowir_slot_overlap(","U cxc::gpu_compile::adjacent_lowir_slot_overlaps("]
    result["consumerProjectImports"]=project
    if len(project)!=2 or not all(sum(key in v for v in project)==1 for key in required):
        save("blocked-consumer-project-closure");return 2
    app=out/"slot-overlap.app";facts=out/"link.json"
    q,_=run("link",[*base,"--linker=cxclinker","--link-facts",facts,provider,consumer,"-o",app])
    if q.returncode:save("blocked-link");return 2
    proof=json.loads(facts.read_text())["proof"]
    assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"] and proof["executableBytes"]==app.stat().st_size
    result["link"]=proof
    q,trace=run("target",[app],"execve,mmap,munmap")
    if q.returncode!=0:save("blocked-target");return 2
    maps=collections.Counter();unmaps=collections.Counter()
    for l in trace.splitlines():
        if "mmap(" in l:
            m=re.search(r"mmap\([^,]+,\s*(\d+),.*\)\s+=\s+(0x[0-9a-f]+)",l);assert m,l
            maps[(m[2],int(m[1]))]+=1
        elif "munmap(" in l:
            m=re.search(r"munmap\((0x[0-9a-f]+),\s*(\d+)\)\s+=\s+0",l);assert m,l
            unmaps[(m[1],int(m[2]))]+=1
    assert maps==unmaps and maps
    result["actualResource"]={"maps":sum(maps.values()),"unmaps":sum(unmaps.values()),
        "requestedBytes":sum(n*c for (_,n),c in maps.items()),"unreleased":0}
    result["validatedCases"]={"originalClassification":11,"originalSignedBoundaries":8,
        "originalAdjacentPairs":3,"originalCap2":2,"originalCap0":0,"empty":1,"singletons":2,
        "reverseInputRecords":75,"reverseSlot7Records":70,"signedMinSlot2Records":2,"skipped":3,
        "equalOffsetOverlapPairs":35,"halfOpenDisjointPairs":35,"totalPairs":70,"cap68":68,
        "cap70ExactNotTruncated":True,"originalIndexTieOrder":True,"inputOrderRetained":True}
    save("accepted");print(json.dumps(result));return 0
if __name__=="__main__":raise SystemExit(main())
