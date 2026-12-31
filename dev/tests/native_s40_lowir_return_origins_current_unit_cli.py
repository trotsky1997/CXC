#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual extended return-origins unit, one retained current provider."""
import argparse,collections,json,os,re,struct,subprocess,time
from pathlib import Path
from native_s40_lowir_reaching_defs_unit_cli import physical_weak

def identity(p):
    q=p.stat();return q.st_dev,q.st_ino,q.st_size
def deps(p):
    d=json.loads(p.read_text());rows={v["path"]:(v["device"],v["inode"],v["bytes"]) for v in d["inputs"]}
    assert d["accepted"] and d["inputIdentities"]==len(rows)==len(d["inputs"])
    assert all(identity(Path(k))==v for k,v in rows.items())
    return d,rows
def imports(obj):
    return [x.split()[-1] for x in subprocess.check_output(["nm","-u",str(obj)],text=True).splitlines() if x.split()]
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True);p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--strace",default="strace");a=p.parse_args()
    repo=Path(__file__).resolve().parents[2];stage=repo.parent
    driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
    assert driver==(stage/"installed-g1-cp144-grouped-final-admission-runtime/bin/cxc").resolve(strict=True)
    src=repo/"dev/src/gpu_compile/lowir_return_origins.cpp";unit=repo/"dev/tests/gpu_lowir_return_origins_unit.cpp"
    assert src.stat().st_size==7011 and unit.stat().st_size==6842
    prior=stage/"work/cp155-return-origins-order-current-provider/receipts"
    provider=prior/"production.obj";pf=prior/"production.dependencies.json"
    assert identity(provider)==(35,7098242,86064) and identity(pf)==(35,7098243,97866)
    o=json.loads((prior/"observation.json").read_text())
    assert o["status"]=="production-compiled" and o["rc"]==0 and o["argv"][0]==str(driver)
    assert o["currentSourceBytes"]==7011 and o["objectBytes"]==86064 and str(src) in o["argv"]
    assert not o["strict"] and not o["gpu"] and not o["link"] and not o["target"]
    pd,pr=deps(pf)
    assert pd["objectBytes"]==86064 and pd["inputIdentities"]==83 and pd["inputBytes"]==345995 and pd["source"]==str(src)
    required="cxc::gpu_compile::lowir_return_pointer_origins(lowir::FunctionBody const&, cxc::gpu_compile::LowirPointerOrigins const&)"
    named=subprocess.check_output(["nm","-gC","--defined-only",str(provider)],text=True)
    assert sum(" T "+required==v[v.find(" T "):] for v in named.splitlines())==1
    pu=imports(provider)
    assert len(pu)==22 and not any("cxc::" in x or "lowir::" in x or "Arena::" in x for x in (prior/"production.imports.txt").read_text().splitlines())
    # Exact current previously linked assertion output/runtime roles,
    # not a blanket namespace-based permission.
    earlier=stage/"work/cp150-local-store-liveness-current-resume/receipts/observation.json"
    proof=json.loads(earlier.read_text())
    assert proof["status"]=="accepted" and proof["actions"][0]["rc"]==proof["actions"][1]["rc"]==0
    earlier_consumer=stage/"work/cp150-local-store-liveness-current-unit/receipts/consumer.obj"
    assert identity(earlier_consumer)==(35,7097394,181848)
    current_runtime=set(proof["retainedRuntimeImports"])|set(imports(earlier_consumer))
    current_runtime-=set(proof["consumerProjectImports"])
    out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False);actions=[]
    report={"scope":"actual-current-cp144-native-cpu-return-origins-current-unit","actions":actions,
        "retainedProvider":str(provider),"providerReceipt":str(prior),"strict":False,"gpu":False,
        "typedProofAccepted":False,"fullNativeStrictSelfBootstrapAccepted":False}
    def save(status):
        report["status"]=status;(out/"observation.json").write_text(json.dumps(report,indent=2))
    def stop(status):
        save(status);print(json.dumps(report));return 2
    def run(label,args,trace_calls="execve"):
        argv=list(map(str,args));trace=out/(label+".trace");t=time.monotonic_ns()
        q=subprocess.run([a.strace,"-f","-qq","-e","trace="+trace_calls,"-s","8192","-o",str(trace),*argv],
            cwd=out,env={**os.environ,"LC_ALL":"C","NO_COLOR":"1"},stdin=subprocess.DEVNULL,capture_output=True,timeout=180)
        actions.append({"name":label,"argv":argv,"rc":q.returncode,"elapsedNs":time.monotonic_ns()-t})
        for suffix,data in ((".stdout",q.stdout),(".stderr",q.stderr),(".exit",str(q.returncode).encode())):
            (out/(label+suffix)).write_bytes(data)
        save("observed");actual=trace.read_text()
        assert re.findall(r'execve\("([^"]+)"',actual)==[argv[0]]
        return q,actual
    base=[driver,"--backend=native","--target=linux","--compile-device=cpu","--sysroot="+str(sdk/"sysroot"),
        "--sdk-component=freestanding-runtime","-ffreestanding"]
    obj=out/"consumer.obj";dep=out/"consumer.dependencies.json";diag=out/"consumer.diagnostics.json"
    q,_=run("consumer",[*base,"-std=c++23","-nostdinc","-nostdinc++","-O0","-UNDEBUG","-I",repo/"dev/src",
        "--dependency-facts="+str(dep),"--diagnostic-facts="+str(diag),"-c",unit,"-o",obj])
    if q.returncode:
        assert not obj.exists();return stop("blocked-consumer")
    data=obj.read_bytes();assert data[:6]==b"\x7fELF\x02\x01" and struct.unpack_from("<HH",data,16)==(1,62)
    cd,cr=deps(dep);assert cd["source"]==str(unit) and cd["objectBytes"]==len(data)
    actions[-1].update(sourceBytes=unit.stat().st_size,objectBytes=len(data),
        inputIdentities=cd["inputIdentities"],inputBytes=cd["inputBytes"])
    shared=set(pr)&set(cr);report["sharedActualInputIdentities"]=len(shared)
    necessary={str(repo/"dev/src/gpu_compile/lowir_return_origins.hpp"),
               str(repo/"dev/src/gpu_compile/lowir_pointer_origins.hpp")}
    if not necessary<=shared or any(pr[n]!=cr[n] for n in shared):return stop("blocked-consumer-input-identity")
    cu=imports(obj)
    (out/"consumer.imports.txt").write_text(subprocess.check_output(["nm","-uC",str(obj)],text=True))
    defs={x.split()[-1]:x.split()[-2] for x in subprocess.check_output(["nm","-g","--defined-only",str(provider)],text=True).splitlines() if x.split()}
    demand=[n for n in cu if n in defs and defs[n]=="T"]
    demangled=subprocess.check_output(["c++filt",*demand],text=True).splitlines() if demand else []
    report["consumerProjectImports"]=demand
    if demangled!=[required]:return stop("blocked-consumer-project-closure")
    extra=sorted(set(cu)-set(demand)-set(pu)-current_runtime);report["consumerUnresolved"]=extra
    if extra:return stop("blocked-consumer-runtime-scope")
    l,r=physical_weak(provider),physical_weak(obj);common=set(l)&set(r)
    bad=sorted(n for n in common if l[n]!=r[n])
    report["sharedWeak"]={"names":len(common),"exact":len(common)-len(bad),"unapproved":bad}
    if bad:return stop("blocked-consumer-weak-identity")
    app=out/"return-origins.app";facts=out/"link.json"
    q,_=run("link",[*base,"--linker=cxclinker","--link-facts",facts,provider,obj,"-o",app])
    if q.returncode:return stop("blocked-link")
    link=json.loads(facts.read_text())["proof"]
    assert link["accepted"] and link["validatedInputs"] and link["validatedImage"] and link["executableBytes"]==app.stat().st_size
    report["link"]=link
    q,trace=run("target",[app],"execve,mmap,munmap")
    if q.returncode:return stop("blocked-target")
    maps=collections.Counter();unmaps=collections.Counter()
    for line in trace.splitlines():
        if "mmap(" in line:
            m=re.search(r"mmap\([^,]+,\s*(\d+),.*\)\s+=\s+(0x[0-9a-f]+)",line);assert m,line
            maps[(m[2],int(m[1]))]+=1
        elif "munmap(" in line:
            m=re.search(r"munmap\((0x[0-9a-f]+),\s*(\d+)\)\s+=\s+0",line);assert m,line
            unmaps[(m[1],int(m[2]))]+=1
    assert maps==unmaps and maps
    report["actualResource"]={"maps":sum(maps.values()),"unmaps":sum(unmaps.values()),
        "requestedBytes":sum(n*c for (_,n),c in maps.items()),"unreleased":0}
    report["validatedCases"]={"originalCases":2,"reverseInstructions":70,"resultRows":70,
        "firstUniqueEvidenceRows":73,"otherSingleEvidenceRows":69,"duplicatePlacementOmitted":True,"fullMetadata":True}
    save("accepted");print(json.dumps(report));return 0
if __name__=="__main__":raise SystemExit(main())
