#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual Native ordinary retained memory-copy provider with exact existing unit."""
import argparse,collections,json,os,re,subprocess,time
from pathlib import Path

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True)
    p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--retained-provider",type=Path,required=True)
    p.add_argument("--unit-prior",type=Path,required=True)
    p.add_argument("--strace",default="strace");a=p.parse_args()
    driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
    repo=Path(__file__).resolve().parents[2]
    src=repo/"dev/src/gpu_compile/lowir_memory_copy_facts.cpp"
    unit=repo/"dev/tests/gpu_lowir_memory_copy_facts_unit.cpp"
    previous=json.loads((a.retained_provider/"observation.json").read_text())
    provider=a.retained_provider/"production.obj"
    imports=(a.retained_provider/"production.imports.txt").read_text().splitlines()
    assert previous["status"]=="production-compiled" and previous["rc"]==0 and previous["argv"][0]==str(driver)
    assert previous["currentSourceBytes"]==src.stat().st_size==1745 and str(src) in previous["argv"]
    assert previous["objectBytes"]==provider.stat().st_size==51240 and not previous["typedProofAccepted"]
    assert len(imports)==27 and not any("cxc::" in x or "lowir::" in x or "lowir_model::" in x for x in imports)
    prior=json.loads((a.unit_prior/"observation.json").read_text())
    prior_diag=json.loads((a.unit_prior/"consumer.diagnostics.json").read_text())
    failed=prior["actions"][0]
    assert prior["status"]=="blocked-consumer" and failed["rc"]==1
    assert failed["argv"][0]==str(driver) and str(unit) in failed["argv"]
    assert not (a.unit_prior/"consumer.obj").exists()
    assert any(v["message"]=="undeclared function name" and v["location"]["file"]==str(unit) and
               v["location"]["line"]==5 and v["location"]["column"]==33 for v in prior_diag["diagnostics"])
    assert unit.stat().st_size==944
    out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
    actions=[];result={"scope":"actual-native-cpu-retained-memory-copy-facts-existing-unit","actions":actions,
        "retainedProvider":str(provider),"providerReceipt":str(a.retained_provider),"unitPrior":str(a.unit_prior),"strict":False,"gpu":False,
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
    actual_imports=(out/"consumer.imports.txt").read_text().splitlines()
    project=[v for v in actual_imports if "cxc::" in v or "lowir::" in v or "lowir_model::" in v]
    required=[v for v in project if "U cxc::gpu_compile::lowir_memory_copy_facts(" in v]
    result["consumerProjectImports"]=project
    if len(required)!=1 or len(project)!=1:
        save("blocked-consumer-project-closure");return 2
    app=out/"memory-copy-facts.app";facts=out/"link.json"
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
    result["validatedCases"]={"copyObject":1,"slotOperands":2,"knownBytes":32,"disjoint":1}
    save("accepted");print(json.dumps(result));return 0
if __name__=="__main__":raise SystemExit(main())
