#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual original local-facts and slot-address decoder provider after verified consumer imports."""
import argparse,json,os,re,subprocess,time
from pathlib import Path

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True)
    p.add_argument("--inventory",type=Path,required=True)
    p.add_argument("--consumer",type=Path,required=True)
    p.add_argument("--analyzer",type=Path,required=True)
    p.add_argument("--packed-bool",type=Path,required=True)
    p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--strace",default="strace");a=p.parse_args()
    repo=Path(__file__).resolve().parents[2];driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
    src=repo/"dev/src/gpu_compile/lowir_local_facts.cpp"
    inv=json.loads(a.inventory.read_text())
    rows=[v for v in inv["sourceInventory"] if v["id"]=="gpu_compile/lowir_local_facts"]
    assert len(rows)==1 and rows[0]["flags"]==[] and rows[0]["source"]==str(src)
    assert rows[0]["sourceBytes"]==src.stat().st_size==6534
    consumer=json.loads((a.consumer/"observation.json").read_text())
    imports=(a.consumer/"production.imports.txt").read_text()
    assert consumer["status"]=="production-compiled" and consumer["rc"]==0 and not consumer["typedProofAccepted"]
    assert (a.consumer/"production.obj").stat().st_size==consumer["objectBytes"]==73368
    assert "U cxc::gpu_compile::decode_local_slot_address(" in imports
    assert consumer["selectedPackedBoolInput"]["bytes"]==12891
    analyzer=json.loads((a.analyzer/"observation.json").read_text())
    analyzer_imports=(a.analyzer/"production.imports.txt").read_text()
    assert analyzer["status"]=="production-compiled" and analyzer["rc"]==0 and not analyzer["typedProofAccepted"]
    assert (a.analyzer/"production.obj").stat().st_size==analyzer["objectBytes"]==1751472
    assert "U cxc::gpu_compile::collect_local_instruction_facts(" in analyzer_imports
    packed=json.loads((a.packed_bool/"observation.json").read_text())
    assert packed["status"]=="actual-native-ordinary-vector-bool-pass" and packed["actions"][-1]["rc"]==42
    header=sdk/"sysroot/usr/lib/cxc/freestanding-vector/include/cx/native_vector_bool.hpp"
    assert header.is_file()
    out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
    obj=out/"production.obj";dep=out/"production.dependencies.json";diag=out/"production.diagnostics.json";trace=out/"production.trace"
    argv=list(map(str,[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
        "--sysroot="+str(sdk/"sysroot"),"--sdk-component=freestanding-runtime","-ffreestanding","-nostdinc",
        "-nostdinc++","-O0","-fno-strict-aliasing","-I",repo/"dev/src","--dependency-facts="+str(dep),
        "--diagnostic-facts="+str(diag),*rows[0]["flags"],"-c",src,"-o",obj]))
    t=time.monotonic_ns()
    q=subprocess.run([a.strace,"-f","-qq","-e","trace=execve,execveat,connect","-s","8192","-o",str(trace),*argv],
        cwd=repo/"dev",env={**os.environ,"LC_ALL":"C","NO_COLOR":"1"},stdin=subprocess.DEVNULL,capture_output=True,timeout=180)
    result={"scope":"actual-original-local-decoder-provider-ordinary-compile-only","priorInventory":str(a.inventory),
        "sourceInventoryRow":rows[0],"currentSourceBytes":src.stat().st_size,"consumerPrior":str(a.consumer),"analyzerPrior":str(a.analyzer),"packedBoolPrior":str(a.packed_bool),"argv":argv,"rc":q.returncode,"elapsedNs":time.monotonic_ns()-t,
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
        actual_headers=[v for v in d["inputs"] if v["path"]==str(header)]
        assert len(actual_headers)==1 and actual_headers[0]["bytes"]==header.stat().st_size
        result["selectedPackedBoolInput"]=actual_headers[0]
        n=subprocess.run(["nm","-uC",str(obj)],capture_output=True,check=True);(out/"production.imports.txt").write_bytes(n.stdout)
        result.update(status="production-compiled",objectBytes=len(data),inputIdentities=d["inputIdentities"],inputBytes=d["inputBytes"])
    (out/"observation.json").write_text(json.dumps(result,indent=2));print(json.dumps(result))
    return 0 if not q.returncode else 2
if __name__=="__main__":raise SystemExit(main())
