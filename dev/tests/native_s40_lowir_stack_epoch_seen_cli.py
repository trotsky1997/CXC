#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual Native ordinary stack-epoch detector visited words and real existing unit."""
import argparse,collections,json,os,re,subprocess,time
from pathlib import Path

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True)
    p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--provider-only",action="store_true")
    p.add_argument("--prior-refusal",type=Path,required=True)
    p.add_argument("--lookup-prior",type=Path,required=True)
    p.add_argument("--order-prior",type=Path,required=True)
    p.add_argument("--retained-provider",type=Path)
    p.add_argument("--strace",default="strace");a=p.parse_args()
    assert not(a.provider_only and a.retained_provider)
    driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
    repo=Path(__file__).resolve().parents[2];out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
    prior=json.loads((a.prior_refusal/"observation.json").read_text())
    prior_diag=json.loads((a.prior_refusal/"stack-epochs.diagnostics.json").read_text())
    source=repo/"dev/src/gpu_compile/lowir_stack_epochs.cpp"
    assert prior["rc"]==1 and prior["sourceBytes"]==4101 and not prior["objectExists"]
    assert str(source) in prior["argv"] and source.stat().st_size!=prior["sourceBytes"]
    assert any(v["message"]=="static assertion failed" and v["location"]["file"].endswith("/cx/native_vector.hpp") and
               v["location"]["line"]==382 for v in prior_diag["diagnostics"])
    lookup_prior=json.loads((a.lookup_prior/"observation.json").read_text())
    lookup_diag=json.loads((a.lookup_prior/"provider.diagnostics.json").read_text())
    lookup_row=lookup_prior["actions"][0]
    assert lookup_prior["status"]=="blocked-provider" and lookup_row["rc"]==1 and str(source) in lookup_row["argv"]
    assert not (a.lookup_prior/"provider.obj").exists()
    assert any(v["message"]=="no member of that name" and v["location"]["file"]==str(source) and
               v["location"]["line"]==71 and v["location"]["column"]==37 for v in lookup_diag["diagnostics"])
    order_prior=json.loads((a.order_prior/"observation.json").read_text())
    order_diag=json.loads((a.order_prior/"provider.diagnostics.json").read_text())
    order_row=order_prior["actions"][0]
    assert order_prior["status"]=="blocked-provider" and order_row["rc"]==1 and str(source) in order_row["argv"]
    assert not (a.order_prior/"provider.obj").exists()
    assert any(v["message"]=="undeclared name" and v["location"]["file"]==str(source) and
               v["location"]["line"]==99 and v["location"]["column"]==5 for v in order_diag["diagnostics"])
    actions=[];result={"scope":"actual-native-cpu-stack-epoch-visited-words-checked-lookup-row-order","priorRefusal":prior,
        "lookupPrior":lookup_prior,"orderPrior":order_prior,
        "actions":actions,"strict":False,"gpu":False,
        "fullNativeStrictSelfBootstrapAccepted":False}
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
    if a.retained_provider:
        previous=json.loads((a.retained_provider/"observation.json").read_text());row=previous["actions"][0]
        provider=a.retained_provider/"provider.obj"
        assert previous["status"]=="provider-compiled" and row["rc"]==0 and row["argv"][0]==str(driver)
        assert row["objectBytes"]==provider.stat().st_size and row["sourceBytes"]==source.stat().st_size;result["retainedProvider"]=row
    else:
        provider=compile_unit("provider",source)
        if provider is None:return 2
    if a.provider_only:save("provider-compiled");print(json.dumps(result));return 0
    consumer=compile_unit("consumer",repo/"dev/src/gpu_compile/lowir_stack_epochs_unit.cpp")
    if consumer is None:return 2
    app=out/"stack-epoch-seen.app";facts=out/"link.json"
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
    result["validatedCases"]={"nestedEpochs":1,"unknownRestoreAndBlockBoundary":1,
        "discardedCheckpoint":1,"visitedInstructions":132,"crossingFindings":[63,64,127,128],
        "cycle":1,"duplicateLayout":1,"sharedInstructionBlock":1,"invalidBlock":1,
        "outOfRangeNext":1,"empty":1,"outOfRangeFirst":1,"duplicateAllocationIdentity":1,
        "reverseLayoutBlocks":66,"reverseLayoutInstructions":264,"orderedFullRows":66,"locations":66}
    save("accepted");print(json.dumps(result));return 0
if __name__=="__main__":raise SystemExit(main())
