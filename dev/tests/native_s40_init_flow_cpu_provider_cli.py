#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual current CPU stages provider for retained initialization flow facts."""
import argparse,json,os,re,subprocess,time
from pathlib import Path

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True)
    p.add_argument("--inventory",type=Path,required=True)
    p.add_argument("--stages-provider",type=Path,required=True)
    p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--strace",default="strace");a=p.parse_args()
    repo=Path(__file__).resolve().parents[2];driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
    src=repo/"dev/src/gpu_compile/stages_cpu.cpp"
    inv=json.loads(a.inventory.read_text())
    rows=[v for v in inv["sourceInventory"] if v["id"]=="gpu_compile/stages_cpu"]
    assert len(rows)==1 and rows[0]["flags"]==[] and rows[0]["source"]==str(src)
    assert rows[0]["sourceBytes"]==5257 and src.stat().st_size==5294
    prior=json.loads((a.stages_provider/"observation.json").read_text())
    imports=(a.stages_provider/"production.imports.txt").read_text().splitlines()
    assert prior["status"]=="production-compiled" and prior["rc"]==0 and not prior["typedProofAccepted"]
    assert prior["argv"][0]==str(driver) and not prior["strict"] and not prior["gpu"]
    assert (a.stages_provider/"production.obj").stat().st_size==prior["objectBytes"]==47784
    assert prior["inputIdentities"]==50 and prior["inputBytes"]==177719
    project=[v for v in imports if "cxc::" in v or "lowir::" in v or "lowir_model::" in v]
    assert len(project)==2
    for demand in ("U cxc::gpu_compile::classify_cpu(","U cxc::gpu_compile::flow_cpu("):
        assert sum(demand in v for v in project)==1
    out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
    obj=out/"production.obj";dep=out/"production.dependencies.json";diag=out/"production.diagnostics.json";trace=out/"production.trace"
    argv=list(map(str,[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
        "--sysroot="+str(sdk/"sysroot"),"--sdk-component=freestanding-runtime","-ffreestanding","-nostdinc",
        "-nostdinc++","-O0","-fno-strict-aliasing","-I",repo/"dev/src","--dependency-facts="+str(dep),
        "--diagnostic-facts="+str(diag),*rows[0]["flags"],"-c",src,"-o",obj]))
    t=time.monotonic_ns()
    q=subprocess.run([a.strace,"-f","-qq","-e","trace=execve,execveat,connect","-s","8192","-o",str(trace),*argv],
        cwd=repo/"dev",env={**os.environ,"LC_ALL":"C","NO_COLOR":"1"},stdin=subprocess.DEVNULL,capture_output=True,timeout=180)
    result={"scope":"actual-current-init-flow-cpu-provider-ordinary-compile-only","priorInventory":str(a.inventory),
        "sourceInventoryRow":rows[0],"currentSourceBytes":src.stat().st_size,"retainedStagesProvider":str(a.stages_provider),"argv":argv,"rc":q.returncode,"elapsedNs":time.monotonic_ns()-t,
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
        assert " T cxc::gpu_compile::flow_cpu(" in n.stdout.decode()
        assert " T cxc::gpu_compile::classify_cpu(" in n.stdout.decode()
        result.update(status="production-compiled",objectBytes=len(data),inputIdentities=d["inputIdentities"],inputBytes=d["inputBytes"])
    (out/"observation.json").write_text(json.dumps(result,indent=2));print(json.dumps(result))
    return 0 if not q.returncode else 2
if __name__=="__main__":raise SystemExit(main())
