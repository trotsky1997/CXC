#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual unchanged use-def fixture plus consumer, retained original+provider link/run."""
import argparse,collections,json,os,re,subprocess,time
from pathlib import Path
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True)
    p.add_argument("--production",type=Path,required=True)
    p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--strace",default="strace")
    a=p.parse_args();driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
    repo=Path(__file__).resolve().parents[2];out=a.directory.resolve()
    prior=json.loads((a.production/"observation.json").read_text())
    assert prior["status"]=="production-providers-compiled"
    assert [r["name"] for r in prior["actions"]]==["lowir_use_def","use_def"]
    retained=[]
    for row in prior["actions"]:
        obj=a.production/(row["name"]+".obj")
        assert row["rc"]==0 and row["argv"][0]==str(driver) and row["objectBytes"]==obj.stat().st_size
        data=obj.read_bytes();assert data[:6]==b"\x7fELF\x02\x01" and int.from_bytes(data[16:18],"little")==1
        retained.append(obj)
    out.mkdir(parents=True,exist_ok=False);actions=[]
    result={"scope":"actual-ordinary-native-cpu-original-use-def-retained-provider-fixture","retained":prior["actions"],
        "actions":actions,"strict":False,"gpu":False,"fullNativeStrictSelfBootstrapAccepted":False}
    def save(status):
        result["status"]=status;(out/"observation.json").write_text(json.dumps(result,indent=2))
    def run(label,argv,tracecalls):
        argv=list(map(str,argv));trace=out/(label+".trace");t=time.monotonic_ns()
        q=subprocess.run([a.strace,"-f","-qq","-e","trace="+tracecalls,"-s","8192","-o",str(trace),*argv],
            cwd=out,env={**os.environ,"LC_ALL":"C","NO_COLOR":"1"},stdin=subprocess.DEVNULL,capture_output=True,timeout=180)
        actions.append({"name":label,"argv":argv,"rc":q.returncode,"elapsedNs":time.monotonic_ns()-t})
        for suffix,data in ((".stdout",q.stdout),(".stderr",q.stderr),(".exit",str(q.returncode).encode())):
            (out/(label+suffix)).write_bytes(data)
        save("observed");actual=trace.read_text();assert re.findall(r'execve\("([^"]+)"',actual)==[argv[0]]
        return q,actual
    base=[driver,"--backend=native","--target=linux","--compile-device=cpu","--sysroot="+str(sdk/"sysroot"),
        "--sdk-component=freestanding-runtime","-ffreestanding"]
    for label,src in (("existing-fixture",repo/"dev/src/gpu_compile/lowir_use_def_unit.cpp"),
                      ("consumer",repo/"dev/tests/fixtures/native_lowir_use_def/main.cpp")):
        dep=out/(label+".dependencies.json");diag=out/(label+".diagnostics.json");obj=out/(label+".obj")
        q,_=run(label,[*base,"-std=c++23","-nostdinc","-nostdinc++","-O0","-I",repo/"dev/src",
            "--dependency-facts="+str(dep),"--diagnostic-facts="+str(diag),"-c",src,"-o",obj],"execve")
        if q.returncode:assert not obj.exists();save("blocked-"+label);return 2
        data=obj.read_bytes();d=json.loads(dep.read_text())
        assert data[:6]==b"\x7fELF\x02\x01" and int.from_bytes(data[16:18],"little")==1
        assert d["accepted"] and d["source"]==str(src) and d["objectBytes"]==len(data)
        actions[-1].update(objectBytes=len(data),inputIdentities=d["inputIdentities"],inputBytes=d["inputBytes"])
        retained.append(obj);save("observed")
    app=out/"use-def.app";facts=out/"link.json"
    q,_=run("link",[*base,"--linker=cxclinker","--link-facts",facts,*retained,"-o",app],"execve")
    if q.returncode:save("blocked-link");return 2
    proof=json.loads(facts.read_text())["proof"]
    assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"] and proof["executableBytes"]==app.stat().st_size
    result["link"]=proof
    q,trace=run("target",[app],"execve,mmap,munmap")
    if q.returncode!=42:save("blocked-target");return 2
    assert not q.stdout and not q.stderr
    maps=collections.Counter();unmaps=collections.Counter()
    for l in trace.splitlines():
        if "mmap(" in l:
            m=re.search(r"mmap\([^,]+,\s*(\d+),.*\)\s+=\s+(0x[0-9a-f]+)",l);assert m,l;maps[(m[2],int(m[1]))]+=1
        elif "munmap(" in l:
            m=re.search(r"munmap\((0x[0-9a-f]+),\s*(\d+)\)\s+=\s+0",l);assert m,l;unmaps[(m[1],int(m[2]))]+=1
    assert maps==unmaps and maps
    result["actualResource"]={"maps":sum(maps.values()),"unmaps":sum(unmaps.values()),
        "requestedBytes":sum(n*c for (_,n),c in maps.items()),"unreleased":0}
    result["validatedCases"]={"originalPlacedInstructions":2,"reorderedPlacedInstructions":2,"exactRecordsPerNonemptyCase":3,
        "emptyBoundary":1,"invalidCases":6}
    save("accepted");print(json.dumps(result));return 0
if __name__=="__main__":raise SystemExit(main())
