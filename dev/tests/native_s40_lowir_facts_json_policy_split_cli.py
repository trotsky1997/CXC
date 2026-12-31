#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual changed precomputed policy and independent body adapter compile-only."""
import argparse,json,os,re,subprocess,time
from pathlib import Path

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler",type=Path,required=True)
    parser.add_argument("--providers",type=Path,required=True)
    parser.add_argument("--stack-prior",type=Path,required=True)
    parser.add_argument("--directory",type=Path,required=True)
    parser.add_argument("--strace",default="strace")
    a=parser.parse_args()
    driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
    repo=Path(__file__).resolve().parents[2];out=a.directory.resolve()
    prior=json.loads((a.providers/"observation.json").read_text())
    stack=json.loads((a.stack_prior/"observation.json").read_text())
    assert prior["status"]=="providers-compiled" and stack["rc"]==1 and not stack["objectExists"]
    assert all(row["argv"][0]==str(driver) and row["rc"]==0 for row in prior["actions"])
    assert stack["argv"][0]==str(driver)
    out.mkdir(parents=True,exist_ok=False);actions=[]
    result={"scope":"actual-precomputed-policy-role-and-independent-body-adapter-compile-only",
            "previousProviders":prior,"previousDetector":stack,"actions":actions,
            "strict":False,"gpu":False,"link":False,"target":False,"detectorProved":False}
    def save(status):
        result["status"]=status;(out/"observation.json").write_text(json.dumps(result,indent=2))
    base=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
        "--sysroot="+str(sdk/"sysroot"),"--sdk-component=freestanding-runtime","-ffreestanding",
        "-nostdinc","-nostdinc++","-O0","-I",repo/"dev/src"]
    for label,name in (("lifetime-policy","native_strict_lifetime_policy.cpp"),
                       ("stack-adapter","native_strict_stack_epoch_policy.cpp")):
        src=repo/"dev/src/gpu_compile"/name;dep=out/(label+".dependencies.json")
        diag=out/(label+".diagnostics.json");obj=out/(label+".obj");trace=out/(label+".trace")
        argv=list(map(str,[*base,"--dependency-facts="+str(dep),"--diagnostic-facts="+str(diag),"-c",src,"-o",obj]))
        t=time.monotonic_ns()
        q=subprocess.run([a.strace,"-f","-qq","-e","trace=execve","-s","8192","-o",str(trace),*argv],
            cwd=out,env={**os.environ,"LC_ALL":"C","NO_COLOR":"1"},stdin=subprocess.DEVNULL,capture_output=True,timeout=180)
        row={"name":label,"argv":argv,"rc":q.returncode,"elapsedNs":time.monotonic_ns()-t,"objectExists":obj.exists()}
        actions.append(row)
        for suffix,data in ((".stdout",q.stdout),(".stderr",q.stderr),(".exit",str(q.returncode).encode())):
            (out/(label+suffix)).write_bytes(data)
        save("observed")
        assert re.findall(r'execve\("([^"]+)"',trace.read_text())==[str(driver)]
        if q.returncode:
            assert not obj.exists();save("blocked-"+label);return 2
        data=obj.read_bytes();d=json.loads(dep.read_text())
        assert data[:6]==b"\x7fELF\x02\x01" and int.from_bytes(data[16:18],"little")==1
        assert d["accepted"] and d["source"]==str(src) and d["objectBytes"]==len(data)
        n=subprocess.run(["nm","-uC",str(obj)],capture_output=True,check=True)
        (out/(label+".imports.txt")).write_bytes(n.stdout)
        imports=n.stdout.decode().splitlines();row.update(objectBytes=len(data),
            inputIdentities=d["inputIdentities"],inputBytes=d["inputBytes"],undefinedImports=imports)
        project=[line for line in imports if " U cxc::gpu_compile::" in line]
        save("observed")
        if label=="lifetime-policy":
            assert not project
        else:
            assert len(project)==2 and any("lowir_stack_epoch_accesses" in line for line in project)
            assert any("complete_standalone_stack_epoch_policy" in line for line in project)
    save("policy-split-compiled");print(json.dumps(result));return 0

if __name__=="__main__":raise SystemExit(main())
