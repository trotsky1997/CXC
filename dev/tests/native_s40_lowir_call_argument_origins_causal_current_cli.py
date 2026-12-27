#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""One actual corrected current CP144 Native call-argument-origin provider."""
import argparse,json,os,re,struct,subprocess,time
from pathlib import Path

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True)
    p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--strace",default="strace")
    a=p.parse_args();repo=Path(__file__).resolve().parents[2]
    driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
    assert driver==(repo.parent/"installed-g1-cp144-grouped-final-admission-runtime/bin/cxc").resolve(strict=True)
    src=repo/"dev/src/gpu_compile/lowir_call_argument_origins.cpp"
    assert src.stat().st_size==5682
    inventory=Path("/evidence/S40/receipts/cxc-full-selected-g1-cp31-void-pack-role-filesystem/receipt.json")
    def find(x):
        if isinstance(x,list):
            return [r for v in x for r in find(v)]
        if isinstance(x,dict):
            if x.get("relative")=="dev/src/gpu_compile/lowir_call_argument_origins.cpp":return [x]
            return [r for v in x.values() for r in find(v)]
        return []
    rows=find(json.loads(inventory.read_text()))
    assert len(rows)==1 and rows[0]["flags"]==[] and rows[0]["sourceBytes"]==5457 and rows[0]["source"]==str(src)
    prior=repo.parent/"work/cp163-direct-return-alias-projection-unit/receipts"
    demand="cxc::gpu_compile::analyze_lowir_call_argument_origins(lowir::Program const&, std::vector<cxc::gpu_compile::LowirFunctionPointerOrigins, std::allocator<cxc::gpu_compile::LowirFunctionPointerOrigins> > const&)"
    previous=json.loads((prior/"observation.json").read_text())
    prior_obj=prior/"consumer.obj";st=prior_obj.stat()
    assert (st.st_dev,st.st_ino,st.st_size)==(35,7099557,262192)
    dep=prior/"consumer.dependencies.json";ds=dep.stat()
    assert (ds.st_dev,ds.st_ino,ds.st_size)==(35,7099558,103625)
    assert previous["status"]=="blocked-consumer-project-closure" and len(previous["actions"])==1
    action=previous["actions"][0]
    assert action["rc"]==0 and action["argv"][0]==str(driver) and action["sourceBytes"]==8124 and action["objectBytes"]==262192
    assert not any("CXC_NATIVE_DIRECT_RETURN_PROJECTION_ONLY" in arg for arg in action["argv"])
    assert any(line.strip()=="U "+demand for line in (prior/"consumer.imports.txt").read_text().splitlines())
    refusal_dir=repo.parent/"work/cp164-call-argument-origins-current-provider/receipts"
    refusal=json.loads((refusal_dir/"observation.json").read_text())
    diag=json.loads((refusal_dir/"production.diagnostics.json").read_text())
    assert refusal["status"]=="production-refused" and refusal["rc"]==1 and not refusal["objectExists"]
    assert refusal["currentSourceBytes"]==5457 and refusal["argv"][0]==str(driver)
    assert diag["complete"] and diag["diagnosticCount"]==1
    error=diag["diagnostics"][0]
    assert error["location"]["file"]==str(sdk/"sysroot/usr/lib/cxc/freestanding-memory/include/cx/unordered_table.hpp")
    assert error["location"]["line"]==47 and error["location"]["column"]==14 and error["message"]=="no viable function for the call"
    out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
    obj=out/"production.obj";dep=out/"production.dependencies.json";diag=out/"production.diagnostics.json"
    trace=out/"production.trace"
    argv=[str(driver),"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
        "--sysroot="+str(sdk/"sysroot"),"--sdk-component=freestanding-runtime","-ffreestanding",
        "-nostdinc","-nostdinc++","-O0","-fno-strict-aliasing","-I",str(repo/"dev/src"),
        "--dependency-facts="+str(dep),"--diagnostic-facts="+str(diag),"-c",str(src),"-o",str(obj)]
    report={"scope":"actual-current-cp144-native-cpu-call-argument-origins-causal-provider-compile-only",
        "sourceInventoryRow":rows[0],"priorInventory":str(inventory),"actualDefaultUnitPrior":str(prior),
        "actualPriorDemand":demand,"priorRefusal":str(refusal_dir),"currentSourceBytes":src.stat().st_size,"argv":argv,
        "strict":False,"typedExportRequested":False,"typedProofAccepted":False,"gpu":False,
        "link":False,"target":False,"fullNativeStrictSelfBootstrapAccepted":False}
    def save(status):
        report["status"]=status;(out/"observation.json").write_text(json.dumps(report,indent=2))
    t=time.monotonic_ns()
    q=subprocess.run([a.strace,"-f","-qq","-e","trace=execve","-s","8192","-o",str(trace),*argv],
        cwd=out,env={**os.environ,"LC_ALL":"C","NO_COLOR":"1"},stdin=subprocess.DEVNULL,
        capture_output=True,timeout=180)
    report.update(rc=q.returncode,elapsedNs=time.monotonic_ns()-t,objectExists=obj.exists())
    (out/"production.stdout").write_bytes(q.stdout);(out/"production.stderr").write_bytes(q.stderr)
    (out/"production.exit").write_text(str(q.returncode))
    assert re.findall(r'execve\("([^"]+)"',trace.read_text())==[argv[0]]
    if q.returncode:
        assert not obj.exists();save("production-refused");print(json.dumps(report));return 2
    data=obj.read_bytes();assert data[:6]==b"\x7fELF\x02\x01" and struct.unpack_from("<HH",data,16)==(1,62)
    d=json.loads(dep.read_text())
    assert d["accepted"] and d["source"]==str(src) and d["objectBytes"]==len(data)
    report.update(objectBytes=len(data),inputIdentities=d["inputIdentities"],inputBytes=d["inputBytes"])
    for filename,command in (("production.defined.txt",["nm","-gC","--defined-only",str(obj)]),
        ("production.imports.txt",["nm","-uC",str(obj)]),
        ("production.elf.txt",["readelf","-SWsrg",str(obj)])):
        r=subprocess.run(command,capture_output=True,check=True);(out/filename).write_bytes(r.stdout)
    defined=(out/"production.defined.txt").read_text().splitlines()
    imports=(out/"production.imports.txt").read_text().splitlines()
    report["demandedStrongDefinitions"]=[v for v in defined if " T "+demand==v[v.find(" T "):]]
    report["projectImports"]=[v for v in imports if "cxc::" in v or "lowir::" in v or "lowir_model::" in v or "Arena::" in v]
    report["namedImports"]=len(imports)
    if len(report["demandedStrongDefinitions"])!=1:
        save("production-missing-demanded-export");print(json.dumps(report));return 2
    save("production-compiled");print(json.dumps(report));return 0
if __name__=="__main__":raise SystemExit(main())
