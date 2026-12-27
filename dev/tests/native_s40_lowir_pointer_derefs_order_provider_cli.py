#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual causal typed pointer-dereference ordering provider from actual analyzer import."""
import argparse,json,os,re,subprocess,time
from pathlib import Path

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True)
    p.add_argument("--inventory",type=Path,required=True)
    p.add_argument("--analyzer",type=Path,required=True)
    p.add_argument("--origins-unit",type=Path,required=True)
    p.add_argument("--prior",type=Path,required=True)
    p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--strace",default="strace");a=p.parse_args()
    repo=Path(__file__).resolve().parents[2];driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
    src=repo/"dev/src/gpu_compile/lowir_pointer_derefs.cpp"
    inv=json.loads(a.inventory.read_text())
    rows=[v for v in inv["sourceInventory"] if v["id"]=="gpu_compile/lowir_pointer_derefs"]
    assert len(rows)==1 and rows[0]["flags"]==[] and rows[0]["source"]==str(src)
    assert rows[0]["sourceBytes"]==3165 and src.stat().st_size==4385
    refused=json.loads((a.prior/"observation.json").read_text())
    prior_diag=json.loads((a.prior/"production.diagnostics.json").read_text())
    assert refused["rc"]==1 and refused["status"]=="blocked" and refused["currentSourceBytes"]==3165 and not refused["objectExists"]
    assert prior_diag["complete"] and not prior_diag["accepted"] and prior_diag["diagnosticCount"]==1
    diagnostic=prior_diag["diagnostics"][0]
    assert diagnostic["message"]=="undeclared name" and diagnostic["location"]["file"]==str(src)
    assert diagnostic["location"]["line"]==66 and diagnostic["location"]["column"]==5
    analyzer=json.loads((a.analyzer/"observation.json").read_text())
    imports=(a.analyzer/"production.imports.txt").read_text()
    assert analyzer["status"]=="production-compiled" and analyzer["rc"]==0 and not analyzer["typedProofAccepted"]
    assert (a.analyzer/"production.obj").stat().st_size==analyzer["objectBytes"]==1751472
    assert "U cxc::gpu_compile::lowir_pointer_dereferences(" in imports
    prior=json.loads((a.origins_unit/"observation.json").read_text())
    assert prior["status"]=="accepted" and [x["rc"] for x in prior["actions"]]==[0,0,0]
    assert prior["validatedCases"]["pointerRows"]==7 and prior["validatedCases"]["nullableSentinel"]==1
    assert prior["validatedCases"]["solverRounds"]==3 and prior["validatedCases"]["device"]=="cpu"
    assert prior["actualResource"]["unreleased"]==0 and not prior["strict"] and not prior["gpu"]
    out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
    obj=out/"production.obj";dep=out/"production.dependencies.json";diag=out/"production.diagnostics.json";trace=out/"production.trace"
    argv=list(map(str,[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
        "--sysroot="+str(sdk/"sysroot"),"--sdk-component=freestanding-runtime","-ffreestanding","-nostdinc",
        "-nostdinc++","-O0","-fno-strict-aliasing","-I",repo/"dev/src","--dependency-facts="+str(dep),
        "--diagnostic-facts="+str(diag),*rows[0]["flags"],"-c",src,"-o",obj]))
    t=time.monotonic_ns()
    q=subprocess.run([a.strace,"-f","-qq","-e","trace=execve,execveat,connect","-s","8192","-o",str(trace),*argv],
        cwd=repo/"dev",env={**os.environ,"LC_ALL":"C","NO_COLOR":"1"},stdin=subprocess.DEVNULL,capture_output=True,timeout=180)
    result={"scope":"actual-causal-pointer-derefs-order-provider-ordinary-compile-only","priorInventory":str(a.inventory),
        "sourceInventoryRow":rows[0],"priorActualRefusal":str(a.prior),"currentSourceBytes":src.stat().st_size,"analyzerPrior":str(a.analyzer),"priorVerifiedOriginsUnit":str(a.origins_unit),"argv":argv,"rc":q.returncode,"elapsedNs":time.monotonic_ns()-t,
        "objectExists":obj.exists(),"strict":False,"gpu":False,"link":False,"target":False,
        "typedExportRequested":False,"typedProofAccepted":False,"fullNativeStrictSelfBootstrapAccepted":False}
    for suffix,data in ((".stdout",q.stdout),(".stderr",q.stderr),(".exit",str(q.returncode).encode())):
        (out/("production"+suffix)).write_bytes(data)
    (out/"observation.json").write_text(json.dumps(result,indent=2))
    raw=trace.read_text();assert re.findall(r'execve\("([^"]+)"',raw)==[str(driver)] and "execveat(" not in raw and "connect(" not in raw
    diagnostics=json.loads(diag.read_text())
    assert diagnostics["source"]==str(src) and diagnostics["complete"]
    if q.returncode:
        assert not obj.exists() and not diagnostics["accepted"];result["status"]="blocked"
    else:
        data=obj.read_bytes();d=json.loads(dep.read_text())
        assert diagnostics["accepted"] and data[:6]==b"\x7fELF\x02\x01"
        assert d["accepted"] and d["source"]==str(src) and d["objectBytes"]==len(data)
        n=subprocess.run(["nm","-uC",str(obj)],capture_output=True,check=True);(out/"production.imports.txt").write_bytes(n.stdout)
        n=subprocess.run(["nm","--defined-only","-C",str(obj)],capture_output=True,check=True);(out/"production.defined.txt").write_bytes(n.stdout)
        assert " T cxc::gpu_compile::lowir_pointer_dereferences(" in n.stdout.decode()
        result.update(status="production-compiled",objectBytes=len(data),inputIdentities=d["inputIdentities"],inputBytes=d["inputBytes"])
    (out/"observation.json").write_text(json.dumps(result,indent=2));print(json.dumps(result))
    return 0 if not q.returncode else 2
if __name__=="__main__":raise SystemExit(main())
