#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Continue the actual liveness provider closure; retain accepted liveness and stages objects."""
import argparse,json,os,re,subprocess,time
from pathlib import Path

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True)
    p.add_argument("--production",type=Path,required=True)
    p.add_argument("--prior-providers",type=Path,required=True)
    p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--strace",default="strace")
    a=p.parse_args();driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
    repo=Path(__file__).resolve().parents[2]
    old=json.loads((a.production/"observation.json").read_text())
    prior=json.loads((a.prior_providers/"observations.json").read_text())
    assert old["status"]=="production-compiled" and old["rc"]==0 and old["argv"][0]==str(driver)
    assert old["objectBytes"]==(a.production/"production.obj").stat().st_size
    assert prior["retainedLivenessObject"]==str(a.production/"production.obj")
    stages,failed=prior["actions"];assert stages["name"]=="stages" and stages["rc"]==0 and stages["argv"][0]==str(driver)
    assert stages["objectBytes"]==(a.prior_providers/"stages.obj").stat().st_size
    assert failed["name"]=="stages_cpu" and failed["rc"]==1 and not failed["objectExists"]
    assert failed["argv"][0]==str(driver)
    out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
    base=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
          "--sysroot="+str(sdk/"sysroot"),"--sdk-component=freestanding-runtime","-ffreestanding",
          "-nostdinc","-nostdinc++","-O0","-I",repo/"dev/src"]
    result={"scope":"actual-ordinary-native-cpu-liveness-provider-closure-continuation",
        "retained":[old,stages],"priorRefusal":failed,"actions":[],"strict":False,"gpu":False,"link":False,
        "target":False,"fullNativeStrictSelfBootstrapAccepted":False}
    def save(status):
        result["status"]=status;(out/"observation.json").write_text(json.dumps(result,indent=2))
    for stem in ("stages_cpu","lowir_cfg"):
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
    save("providers-compiled");print(json.dumps(result));return 0
if __name__=="__main__":raise SystemExit(main())
