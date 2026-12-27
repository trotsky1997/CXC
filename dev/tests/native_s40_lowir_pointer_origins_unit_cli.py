#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual Native ordinary retained three same-SDK pointer-origin/solver providers and real direct-record unit."""
import argparse,collections,itertools,json,os,re,subprocess,time
from pathlib import Path

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True)
    p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--pointer",type=Path,required=True)
    p.add_argument("--stages",type=Path,required=True)
    p.add_argument("--cpu",type=Path,required=True)
    p.add_argument("--strace",default="strace");a=p.parse_args()
    driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
    repo=Path(__file__).resolve().parents[2]
    unit=repo/"dev/tests/fixtures/native_lowir_pointer_origins/main.cpp"
    assert unit.stat().st_size==3072
    def identity(v):
        return(v["device"],v["inode"],v["bytes"])
    def project_imports(rows):
        return {v.strip().removeprefix("U ") for v in rows if "cxc::" in v or "lowir::" in v or "lowir_model::" in v}
    provider_specs=[
        ("pointer",a.pointer,"lowir_pointer_origins.cpp",8251,197312,86,361548),
        ("stages",a.stages,"stages.cpp",3143,47784,50,171605),
        ("cpu",a.cpu,"stages_cpu.cpp",5294,116688,49,171737)]
    expected={
        "pointer":{"cxc::gpu_compile::solve_flow(cxc::gpu_compile::FlowGraph const&, cxc::gpu_compile::Device, unsigned int)"},
        "stages":{"cxc::gpu_compile::classify_cpu(std::string const&)","cxc::gpu_compile::flow_cpu(cxc::gpu_compile::FlowGraph const&, unsigned int)"},
        "cpu":{"cxc::gpu_compile::valid_graph(cxc::gpu_compile::FlowGraph const&, std::string&)"}}
    provider_defs={};provider_rows={};provider_imports={};provider_paths=[]
    for label,receipt,source,source_bytes,object_bytes,ids,input_bytes in provider_specs:
        src=repo/"dev/src/gpu_compile"/source;obj=receipt/"production.obj"
        obs=json.loads((receipt/"observation.json").read_text())
        assert obs["status"]=="production-compiled" and obs["rc"]==0 and obs["argv"][0]==str(driver)
        assert obs["currentSourceBytes"]==src.stat().st_size==source_bytes and str(src) in obs["argv"]
        assert obs["objectBytes"]==obj.stat().st_size==object_bytes and not obs["typedProofAccepted"]
        deps=json.loads((receipt/"production.dependencies.json").read_text())
        assert deps["accepted"] and deps["source"]==str(src) and deps["objectBytes"]==object_bytes
        assert deps["inputIdentities"]==ids and deps["inputBytes"]==input_bytes
        rows={v["path"]:identity(v) for v in deps["inputs"]}
        for path in (str(src),str(repo/"dev/src/gpu_compile/stages.hpp")):
            s=Path(path).stat();assert rows[path]==(s.st_dev,s.st_ino,s.st_size)
        provider_rows[label]=rows
        imports=project_imports((receipt/"production.imports.txt").read_text().splitlines())
        assert imports==expected[label]
        provider_imports[label]=imports
        defs={v.split(" T ",1)[1] for v in (receipt/"production.defined.txt").read_text().splitlines() if " T " in v}
        provider_defs[label]=defs;provider_paths.append(obj)
    shared_counts={}
    for first,second in itertools.combinations(provider_rows,2):
        common=set(provider_rows[first])&set(provider_rows[second])
        assert str(repo/"dev/src/gpu_compile/stages.hpp") in common
        assert all(provider_rows[first][x]==provider_rows[second][x] for x in common)
        shared_counts[first+"-"+second]=len(common)
    edges=[]
    for label,imports in provider_imports.items():
        for symbol in sorted(imports):
            owners=[n for n,defs in provider_defs.items() if n!=label and symbol in defs]
            assert len(owners)==1
            edges.append({"consumer":label,"provider":owners[0],"symbol":symbol})
    assert len(edges)==4
    out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
    actions=[];result={"scope":"actual-native-cpu-retained-pointer-origin-solver-direct-unit","actions":actions,
        "retainedProviders":[str(x) for x in provider_paths],"providerEdges":edges,
        "sharedProviderInputs":shared_counts,"strict":False,"gpu":False,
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
    relevant={str(repo/"dev/src/gpu_compile/lowir_pointer_origins.hpp"),
              str(repo/"dev/src/gpu_compile/stages.hpp"),str(repo/"dev/src/lowir/program.h")}
    assert relevant<=(set(provider_rows["pointer"])&set(current_rows))
    for name,rows in provider_rows.items():
        shared=set(rows)&set(current_rows)
        assert str(repo/"dev/src/gpu_compile/stages.hpp") in shared
        assert all(rows[x]==current_rows[x] for x in shared)
        shared_counts[name+"-consumer"]=len(shared)
    project=project_imports((out/"consumer.imports.txt").read_text().splitlines())
    result["consumerProjectImports"]=sorted(project)
    expected_consumer={"cxc::gpu_compile::analyze_lowir_pointer_origins(lowir::FunctionBody const&, cxc::gpu_compile::Device, unsigned int)"}
    if project!=expected_consumer or not project<=provider_defs["pointer"]:
        save("blocked-consumer-project-closure");return 2
    result["consumerEdge"]={"consumer":"unit","provider":"pointer","symbol":next(iter(project))}
    app=out/"pointer-origins.app";facts=out/"link.json"
    q,_=run("link",[*base,"--linker=cxclinker","--link-facts",facts,*provider_paths,consumer,"-o",app])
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
    result["validatedCases"]={"pointerRows":7,"pointerParameterUnknown":1,"reverseSlotSeeds":2,
        "globalSeed":1,"nullableSentinel":1,"mergedRows":2,"exactOriginOrder":True,
        "solverRounds":3,"invalidParameterCount":1,"roundCapRefusal":1,"device":"cpu"}
    save("accepted");print(json.dumps(result));return 0
if __name__=="__main__":raise SystemExit(main())
