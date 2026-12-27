#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual causal LowIR initialization-facts entry seed append."""
import argparse,json,os,re,subprocess,time
from pathlib import Path

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True)
    p.add_argument("--inventory",type=Path,required=True)
    p.add_argument("--analyzer",type=Path,required=True)
    p.add_argument("--overlap-unit",type=Path,required=True)
    p.add_argument("--original",type=Path,required=True)
    p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--strace",default="strace");a=p.parse_args()
    repo=Path(__file__).resolve().parents[2];driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
    src=repo/"dev/src/gpu_compile/lowir_init_facts.cpp"
    inv=json.loads(a.inventory.read_text())
    rows=[v for v in inv["sourceInventory"] if v["id"]=="gpu_compile/lowir_init_facts"]
    assert len(rows)==1 and rows[0]["flags"]==[] and rows[0]["source"]==str(src)
    assert rows[0]["sourceBytes"]==11103 and src.stat().st_size==11112
    original=json.loads((a.original/"observation.json").read_text())
    previous=json.loads((a.original/"production.diagnostics.json").read_text())
    assert original["status"]=="blocked" and original["rc"]==1 and original["currentSourceBytes"]==11103
    assert not original["objectExists"] and not (a.original/"production.obj").exists()
    assert previous["complete"] and not previous["accepted"] and previous["diagnosticCount"]==1
    cause=previous["diagnostics"][0]
    assert cause["message"]=="no viable function for the call" and cause["location"]["line"]==88 and cause["location"]["column"]==5
    analyzer=json.loads((a.analyzer/"observation.json").read_text())
    imports=(a.analyzer/"production.imports.txt").read_text()
    assert analyzer["status"]=="production-compiled" and analyzer["rc"]==0 and not analyzer["typedProofAccepted"]
    assert (a.analyzer/"production.obj").stat().st_size==analyzer["objectBytes"]==1751472
    assert "U cxc::gpu_compile::analyze_init_facts(" in imports
    prior=json.loads((a.overlap_unit/"observation.json").read_text())
    assert prior["status"]=="accepted" and [x["rc"] for x in prior["actions"]]==[0,0,0]
    assert prior["validatedCases"]["totalPairs"]==70 and prior["validatedCases"]["cap68"]==68
    assert prior["validatedCases"]["originalIndexTieOrder"] and prior["validatedCases"]["cap70ExactNotTruncated"]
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
    result={"scope":"actual-causal-lowir-init-facts-seed-provider-ordinary-compile-only","priorInventory":str(a.inventory),
        "originalRefusal":str(a.original),"sourceInventoryRow":rows[0],"currentSourceBytes":src.stat().st_size,"analyzerPrior":str(a.analyzer),"priorVerifiedOverlapUnit":str(a.overlap_unit),"argv":argv,"rc":q.returncode,"elapsedNs":time.monotonic_ns()-t,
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
        assert " T cxc::gpu_compile::analyze_init_facts(" in n.stdout.decode()
        assert " T cxc::gpu_compile::lower_init_facts(" in n.stdout.decode()
        assert " T cxc::gpu_compile::init_diagnostics(" in n.stdout.decode()
        result.update(status="production-compiled",objectBytes=len(data),inputIdentities=d["inputIdentities"],inputBytes=d["inputBytes"])
    (out/"observation.json").write_text(json.dumps(result,indent=2));print(json.dumps(result))
    return 0 if not q.returncode else 2
if __name__=="__main__":raise SystemExit(main())
