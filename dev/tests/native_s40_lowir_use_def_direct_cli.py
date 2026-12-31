#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual ordinary Native CPU use-def production and provider compile-only gate."""
import argparse,json,os,re,subprocess,time
from pathlib import Path
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True)
    p.add_argument("--strict-prior",type=Path,required=True)
    p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--strace",default="strace")
    a=p.parse_args();driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
    repo=Path(__file__).resolve().parents[2]
    prior=json.loads((a.strict_prior/"observation.json").read_text())
    src=repo/"dev/src/gpu_compile/lowir_use_def.cpp"
    assert prior["sourceInventoryRow"]["source"]==str(src) and prior["sourceInventoryRow"]["sourceBytes"]==src.stat().st_size
    assert prior["rc"]==1 and prior["strict"] and not prior["objectExists"] and not prior["gpu"]
    out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
    base=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
        "--sysroot="+str(sdk/"sysroot"),"--sdk-component=freestanding-runtime","-ffreestanding",
        "-nostdinc","-nostdinc++","-O0","-I",repo/"dev/src"]
    result={"scope":"actual-ordinary-native-cpu-original-use-def-production-compile-only",
        "strictPrior":prior,"actions":[],"strict":False,"gpu":False,"link":False,"target":False,
        "fullNativeStrictSelfBootstrapAccepted":False}
    def save(status):
        result["status"]=status;(out/"observation.json").write_text(json.dumps(result,indent=2))
    for stem in ("lowir_use_def","use_def"):
        src=repo/("dev/src/gpu_compile/"+stem+".cpp")
        dep=out/(stem+".dependencies.json");diag=out/(stem+".diagnostics.json")
        obj=out/(stem+".obj");trace=out/(stem+".trace")
        argv=list(map(str,[*base,"--dependency-facts="+str(dep),"--diagnostic-facts="+str(diag),"-c",src,"-o",obj]))
        t=time.monotonic_ns()
        q=subprocess.run([a.strace,"-f","-qq","-e","trace=execve","-s","8192","-o",str(trace),*argv],
            cwd=out,env={**os.environ,"LC_ALL":"C","NO_COLOR":"1"},stdin=subprocess.DEVNULL,capture_output=True,timeout=180)
        row={"name":stem,"argv":argv,"rc":q.returncode,"elapsedNs":time.monotonic_ns()-t,"objectExists":obj.exists()}
        result["actions"].append(row)
        for suffix,data in ((".stdout",q.stdout),(".stderr",q.stderr),(".exit",str(q.returncode).encode())):
            (out/(stem+suffix)).write_bytes(data)
        save("observed")
        assert re.findall(r'execve\("([^"]+)"',trace.read_text())==[str(driver)]
        if q.returncode:
            assert not obj.exists();save("blocked");print(json.dumps(result));return 2
        data=obj.read_bytes()
        assert data[:6]==b"\x7fELF\x02\x01" and int.from_bytes(data[16:18],"little")==1
        d=json.loads(dep.read_text())
        assert d["accepted"] and d["source"]==str(src) and d["objectBytes"]==len(data)
        row.update(objectBytes=len(data),inputIdentities=d["inputIdentities"],inputBytes=d["inputBytes"])
        save("observed")
    save("production-providers-compiled");print(json.dumps(result));return 0
if __name__=="__main__":raise SystemExit(main())
