#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual ordinary Native CPU full counted LowIR facts writer compile only."""
import argparse,json,os,re,subprocess,time
from pathlib import Path
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True)
    p.add_argument("--strict-prior",type=Path,required=True)
    p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--strace",default="strace")
    a=p.parse_args();driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
    repo=Path(__file__).resolve().parents[2];src=repo/"dev/src/gpu_compile/lowir_facts_json.cpp"
    chosen=sdk/"sysroot/usr/lib/cxc/freestanding-string/include/cx/native_decimal_tail.hpp"
    owned=repo/"sdk/runtime/include/cx/native_decimal_tail.hpp"
    assert chosen.read_bytes()==owned.read_bytes()
    prior=json.loads((a.strict_prior/"observation.json").read_text())
    assert prior["sourceInventoryRow"]["source"]==str(repo/"dev/src/gpu_compile/lowir_facts.cpp")
    assert prior["rc"]==1 and prior["strict"]
    assert not prior["objectExists"] and not prior["gpu"]
    out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
    dep=out/"production.dependencies.json";diag=out/"production.diagnostics.json"
    obj=out/"production.obj";trace=out/"production.trace"
    argv=list(map(str,[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
        "--sysroot="+str(sdk/"sysroot"),"--sdk-component=freestanding-runtime","-ffreestanding",
        "-nostdinc","-nostdinc++","-O0","-I",repo/"dev/src","--dependency-facts="+str(dep),
        "--diagnostic-facts="+str(diag),"-c",src,"-o",obj]))
    t=time.monotonic_ns()
    q=subprocess.run([a.strace,"-f","-qq","-e","trace=execve","-s","8192","-o",str(trace),*argv],
        cwd=out,env={**os.environ,"LC_ALL":"C","NO_COLOR":"1"},stdin=subprocess.DEVNULL,capture_output=True,timeout=180)
    result={"scope":"actual-ordinary-native-cpu-lowir-facts-json-production-compile-only",
        "argv":argv,"rc":q.returncode,"elapsedNs":time.monotonic_ns()-t,"objectExists":obj.exists(),
        "strictPrior":prior,"strict":False,"gpu":False,"link":False,"target":False,
        "fullNativeStrictSelfBootstrapAccepted":False}
    for suffix,data in ((".stdout",q.stdout),(".stderr",q.stderr),(".exit",str(q.returncode).encode())):
        (out/("production"+suffix)).write_bytes(data)
    (out/"observation.json").write_text(json.dumps(result,indent=2))
    assert re.findall(r'execve\("([^"]+)"',trace.read_text())==[str(driver)]
    if q.returncode:
        assert not obj.exists();result["status"]="blocked"
    else:
        data=obj.read_bytes();assert data[:6]==b"\x7fELF\x02\x01" and int.from_bytes(data[16:18],"little")==1
        d=json.loads(dep.read_text());assert d["accepted"] and d["source"]==str(src) and d["objectBytes"]==len(data)
        decimal_inputs=[row for row in d["inputs"] if Path(row["path"]).name=="native_decimal_tail.hpp"]
        assert len(decimal_inputs)==1 and Path(decimal_inputs[0]["path"]).resolve()==chosen.resolve()
        policy=repo/"dev/src/gpu_compile/native_strict_lifetime_policy.hpp"
        policy_inputs=[row for row in d["inputs"] if Path(row["path"]).resolve()==policy.resolve()]
        assert len(policy_inputs)==1 and policy_inputs[0]["bytes"]==policy.stat().st_size
        result.update(status="production-compiled",objectBytes=len(data),inputIdentities=d["inputIdentities"],inputBytes=d["inputBytes"],decimalHeaderIdentity=decimal_inputs[0],lifetimePolicyHeaderIdentity=policy_inputs[0])
    (out/"observation.json").write_text(json.dumps(result,indent=2));print(json.dumps(result))
    return 0 if not q.returncode else 2
if __name__=="__main__":raise SystemExit(main())
