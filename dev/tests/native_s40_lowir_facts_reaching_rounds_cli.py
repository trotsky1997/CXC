#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual ordinary Native original analyzer after exact rounds-scalar correction."""
import argparse,json,os,re,subprocess,time
from pathlib import Path

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True)
    p.add_argument("--strict-prior",type=Path,required=True)
    p.add_argument("--inventory-prior",type=Path,required=True)
    p.add_argument("--typed-budget-prior",type=Path,help="Retain actual prior typed export budget refusal; omit only the optional typed export")
    p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--strace",default="strace");a=p.parse_args()
    repo=Path(__file__).resolve().parents[2];driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
    prior=json.loads((a.strict_prior/"observation.json").read_text())
    src=repo/"dev/src/gpu_compile/lowir_facts.cpp"
    original=json.loads((a.inventory_prior/"observation.json").read_text())
    assert original["sourceInventoryRow"]["source"]==str(src) and original["sourceInventoryRow"]["flags"]==[]
    assert original["sourceInventoryRow"]["sourceBytes"]==100323 and str(src) in prior["argv"]
    assert prior["rc"]==1 and prior["strict"] and not prior["objectExists"]
    assert prior["currentSourceBytes"]!=src.stat().st_size
    typed_budget=None
    if a.typed_budget_prior:
        typed_budget=json.loads((a.typed_budget_prior/"observation.json").read_text())
        actual_diag=json.loads((a.typed_budget_prior/"production.diagnostics.json").read_text())
        assert typed_budget["rc"]==1 and not typed_budget["objectExists"]
        assert typed_budget["currentSourceBytes"]==src.stat().st_size and typed_budget["argv"][0]==str(driver)
        assert any(v.get("message")=="native typed facts entity identity budget exceeded" for v in actual_diag["diagnostics"])
    out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
    obj=out/"production.obj";dep=out/"production.dependencies.json";diag=out/"production.diagnostics.json";trace=out/"production.trace";typed=out/"production.typed.json"
    argv=list(map(str,[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
        "--sysroot="+str(sdk/"sysroot"),"--sdk-component=freestanding-runtime","-ffreestanding","-nostdinc",
        "-nostdinc++","-O0","-fno-strict-aliasing","-I",repo/"dev/src","--dependency-facts="+str(dep),
        "--diagnostic-facts="+str(diag),*([] if typed_budget else ["--typed-facts="+str(typed)]),"-c",src,"-o",obj]))
    t=time.monotonic_ns()
    q=subprocess.run([a.strace,"-f","-qq","-e","trace=execve,execveat,connect","-s","8192","-o",str(trace),*argv],
        cwd=repo/"dev",env={**os.environ,"LC_ALL":"C","NO_COLOR":"1"},stdin=subprocess.DEVNULL,capture_output=True,timeout=180)
    result={"scope":"actual-original-analyzer-ordinary-native-rounds-scalar-causal-compile-only","argv":argv,
        "rc":q.returncode,"elapsedNs":time.monotonic_ns()-t,"currentSourceBytes":src.stat().st_size,
        "objectExists":obj.exists(),"strictPrior":prior,"sourceInventoryRow":original["sourceInventoryRow"],"strict":False,"gpu":False,"link":False,"target":False,
        "fullNativeStrictSelfBootstrapAccepted":False,"typedExportRequested":not bool(typed_budget),"typedBudgetPrior":typed_budget,"typedProofAccepted":False}
    for suffix,data in ((".stdout",q.stdout),(".stderr",q.stderr),(".exit",str(q.returncode).encode())):
        (out/("production"+suffix)).write_bytes(data)
    (out/"observation.json").write_text(json.dumps(result,indent=2))
    raw=trace.read_text();assert re.findall(r'execve\("([^"]+)"',raw)==[str(driver)] and "execveat(" not in raw and "connect(" not in raw
    if q.returncode:
        assert not obj.exists();result["status"]="blocked"
    else:
        data=obj.read_bytes();d=json.loads(dep.read_text())
        assert data[:6]==b"\x7fELF\x02\x01" and d["accepted"] and d["source"]==str(src) and d["objectBytes"]==len(data)
        n=subprocess.run(["nm","-uC",str(obj)],capture_output=True,check=True);(out/"production.imports.txt").write_bytes(n.stdout)
        result.update(status="production-compiled",objectBytes=len(data),inputIdentities=d["inputIdentities"],inputBytes=d["inputBytes"])
        if not typed_budget:
            t=json.loads(typed.read_text());assert isinstance(t,dict)
            result.update(typedFacts=str(typed),typedFactsBytes=typed.stat().st_size)
        else:assert not typed.exists()
    (out/"observation.json").write_text(json.dumps(result,indent=2));print(json.dumps(result))
    return 0 if not q.returncode else 2
if __name__=="__main__":raise SystemExit(main())
