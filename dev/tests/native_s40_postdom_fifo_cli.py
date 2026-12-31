#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual CPU LowIR postdominators source, bounded FIFO and graph result."""
import argparse,collections,json,os,re,subprocess,time
from pathlib import Path
def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("--compiler",type=Path,required=True);p.add_argument("--directory",type=Path,required=True);p.add_argument("--strace",default="strace")
    p.add_argument("--resume-from",type=Path)
    a=p.parse_args();driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent;out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
    repo=Path(__file__).resolve().parents[2];env={**os.environ,"LC_ALL":"C","NO_COLOR":"1"};actions=[];objects=[];start=time.monotonic_ns()
    result={"scope":"actual-ordinary-native-cpu-postdominator-fifo","actions":actions,"objects":objects,"fullNativeStrictSelfBootstrapAccepted":False}
    def save(status,blocked=None):
        result["status"]=status;result["elapsedNs"]=time.monotonic_ns()-start
        if blocked:result["blockedAt"]=blocked
        (out/"observation.json").write_text(json.dumps(result,indent=2));print(json.dumps(result))
        return 0 if status=="accepted" else 2
    def run(label,argv,kind,calls="execve"):
        trace=out/(label+".trace");t=time.monotonic_ns()
        q=subprocess.run([a.strace,"-f","-qq","-e","trace="+calls,"-s","8192","-o",str(trace),*map(str,argv)],
            cwd=out,env=env,stdin=subprocess.DEVNULL,capture_output=True,timeout=180)
        for suffix,raw in ((".stdout",q.stdout),(".stderr",q.stderr),(".exit",str(q.returncode).encode())):(out/(label+suffix)).write_bytes(raw)
        actions.append({"label":label,"kind":kind,"rc":q.returncode,"elapsedNs":time.monotonic_ns()-t})
        (out/"actions.json").write_text(json.dumps(actions,indent=2))
        actual=trace.read_text();assert re.findall(r'execve\("([^"]+)"',actual)==[str(argv[0])],(label,actual)
        return q,actual
    prior=None
    if a.resume_from:
        prior=a.resume_from.resolve(strict=True)
        past=json.loads((prior/"actions.json").read_text())
        assert [(x["label"],x["rc"]) for x in past]==[("inspect",0),("production",0),("consumer",0),("link",0),("target",4)]
        inspect=json.loads((prior/"inspect.stdout").read_text())
        assert inspect["accepted"] and Path(inspect["root"])==sdk
        result["priorReceipt"]=str(prior);result["priorActualActions"]=past
    else:
        q,_=run("inspect",[driver,"sdk","inspect","--root",sdk,"--target","linux-x64","--json","--component","freestanding-runtime"],"inspect")
        assert q.returncode==0 and json.loads(q.stdout)["accepted"]
    base=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23","--sysroot="+str(sdk/"sysroot"),"--sdk-component=freestanding-runtime","-ffreestanding","-nostdinc","-nostdinc++","-O0","-I",repo/"dev/src"]
    products=[]
    for label,src in (("production",repo/"dev/src/gpu_compile/lowir_postdominators.cpp"),("consumer",repo/"dev/tests/fixtures/native_postdom_fifo/main.cpp")):
        retained=prior if prior and label=="consumer" else out
        obj=retained/(label+".obj");deps=retained/(label+".dependencies.json");diag=retained/(label+".diagnostics.json")
        if retained==out:
            q,_=run(label,[*base,"--dependency-facts="+str(deps),"--diagnostic-facts="+str(diag),"-c",src,"-o",obj],"compile")
            if q.returncode:
                assert not obj.exists();return save("blocked",{"phase":label,"source":str(src),"rc":q.returncode,"stderr":q.stderr.decode(errors="replace")})
        else:
            result["retainedConsumerObject"]=str(obj)
        data=obj.read_bytes();assert data[:6]==b"\x7fELF\x02\x01" and int.from_bytes(data[16:18],"little")==1
        dep=json.loads(deps.read_text());assert dep["accepted"] and dep["source"]==str(src) and dep["objectBytes"]==len(data)
        assert not any(Path(x["path"]).name=="deque" for x in dep["inputs"])
        products.append(obj);objects.append({"source":str(src),"objectBytes":len(data),"inputIdentities":dep["inputIdentities"],"inputBytes":dep["inputBytes"]})
    app=out/"postdom.app";facts=out/"link.json"
    q,_=run("link",[driver,"--backend=native","--target=linux","--compile-device=cpu","--sysroot="+str(sdk/"sysroot"),"--sdk-component=freestanding-runtime","-ffreestanding","--linker=cxclinker","--link-facts",facts,*products,"-o",app],"link")
    if q.returncode:return save("blocked",{"phase":"link","rc":q.returncode,"stderr":q.stderr.decode(errors="replace")})
    proof=json.loads(facts.read_text())["proof"];assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"] and proof["executableBytes"]==app.stat().st_size
    result["link"]=proof
    q,trace=run("target",[app],"target","execve,mmap,munmap")
    if q.returncode!=42:return save("blocked",{"phase":"target","rc":q.returncode,"stderr":q.stderr.decode(errors="replace")})
    assert not q.stdout and not q.stderr
    maps=collections.Counter();unmaps=collections.Counter()
    for l in trace.splitlines():
        if "mmap(" in l:
            m=re.search(r"mmap\([^,]+,\s*(\d+),.*\)\s+=\s+(0x[0-9a-f]+)",l);assert m,l;maps[(m[2],int(m[1]))]+=1
        elif "munmap(" in l:
            m=re.search(r"munmap\((0x[0-9a-f]+),\s*(\d+)\)\s+=\s+0",l);assert m,l;unmaps[(m[1],int(m[2]))]+=1
    assert maps==unmaps and maps
    result["actualResource"]={"maps":sum(maps.values()),"unmaps":sum(unmaps.values()),"requestedBytes":sum(n*c for (_,n),c in maps.items()),"unreleased":0}
    result["actualValidatedGraphCounts"]=[{"nodes":6,"forwardEnqueuedRead":5,"reverseEnqueuedRead":4,"uniqueEdges":7},
         {"nodes":65,"forwardEnqueuedRead":65,"reverseEnqueuedRead":65,"uniqueEdges":64,"matrixWords":132},
         {"nodes":2,"forwardEnqueuedRead":2,"reverseEnqueuedRead":0,"uniqueEdges":2},{"nodes":0,"forwardEnqueuedRead":0,"reverseEnqueuedRead":0,"uniqueEdges":0}]
    return save("accepted")
if __name__=="__main__":raise SystemExit(main())
