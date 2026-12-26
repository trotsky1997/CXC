#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual production FlatMap typed counted-array growth, rollback, physical work."""
import argparse,json,os,re,resource,subprocess,time
from pathlib import Path
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True);p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--strace",default="strace")
    a=p.parse_args();driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
    out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False);start=time.monotonic();events=[]
    repo=Path(__file__).resolve().parents[2];source=Path(__file__).resolve().parent/"fixtures/native_flat_map_counted/main.cpp"
    resource.setrlimit(resource.RLIMIT_CORE,(0,0))
    flags=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",f"--sysroot={sdk/'sysroot'}",
           "--sdk-component=freestanding-runtime","-ffreestanding","-O0","-nostdinc","-nostdinc++"]
    def run(label,args,status,trace_set="execve"):
        trace=out/(label+".trace");t=time.monotonic()
        q=subprocess.run([a.strace,"-f","-qq","-e","trace="+trace_set,"-s","8192","-o",str(trace),*map(str,args)],
            cwd=out,env={**os.environ,"LC_ALL":"C","NO_COLOR":"1"},capture_output=True,timeout=180,umask=0o077)
        events.append({"label":label,"rc":q.returncode,"argv":list(map(str,args)),"elapsedSeconds":time.monotonic()-t})
        (out/(label+".stdout")).write_bytes(q.stdout);(out/(label+".stderr")).write_bytes(q.stderr)
        (out/"events.json").write_text(json.dumps(events,indent=2));raw=trace.read_text()
        assert re.findall(r'execve\("([^"]+)"',raw)==[str(args[0])] and q.returncode==status,(label,q.returncode,q.stderr)
        return raw,q
    obj=out/"map.obj";dep=out/"dependencies.json";diag=out/"diagnostic.json"
    run("compile",[*flags,"--dependency-facts="+str(dep),"--diagnostic-facts="+str(diag),"-c",source,"-o",obj],0)
    d=json.loads(dep.read_text());paths={Path(x["path"]).resolve() for x in d["inputs"]}
    assert d["accepted"] and d["complete"] and d["objectBytes"]==obj.stat().st_size
    assert {source,repo/"dev/src/support/flat_map.h",repo/"dev/src/support/counted_array.h"}<=paths
    exe=out/"map.app";facts=out/"link.json"
    run("link",[*flags,obj,"--linker=cxclinker","--link-facts",facts,"-o",exe],0)
    proof=json.loads(facts.read_text())["proof"]
    assert proof["accepted"] and proof["validatedImage"] and proof["sdkMemoryMembersSelected"]==1
    assert proof["sdkStdexceptMembersSelected"]==1
    raw,q=run("target",[exe],42,"execve,mmap,munmap")
    m=re.fullmatch(rb"map (\d+) 2 32 40\nrollback 2 32 33\n",q.stdout)
    assert m and int(m[1])>40 and not q.stderr,q.stdout
    maps=unmaps=0;live={};allocations=[]
    for ln in raw.splitlines():
        a1=re.search(r"\bmmap\(NULL, (\d+), PROT_READ\|PROT_WRITE, MAP_PRIVATE\|MAP_ANONYMOUS, -1, 0\)\s+= (0x[0-9a-f]+)",ln)
        if a1:
            extent,address=int(a1[1]),a1[2];assert address not in live
            live[address]=extent;allocations.append(extent);maps+=1
        a2=re.search(r"\bmunmap\((0x[0-9a-f]+), (\d+)\)\s+= 0$",ln)
        if a2:
            address,extent=a2[1],int(a2[2]);assert live.pop(address,None)==extent;unmaps+=1
    assert maps==unmaps+1 and list(live.values())==[1048576],(maps,unmaps,live)
    raw,_=run("index-refusal",[exe,"bad-index"],-4)
    assert "SIGILL" in raw
    result={"scope":"actual-production-flat-map-counted-owner","actions":events,"fullNativeStrictSelfBootstrapAccepted":False,
            "objectBytes":obj.stat().st_size,"actualInputs":len(paths),"link":proof,"probeSteps":int(m[1]),
            "physicalMaps":maps,"physicalReleases":unmaps,"allocationExtents":allocations,"remaining":live,
            "elapsedSeconds":time.monotonic()-start}
    (out/"observation.json").write_text(json.dumps(result,indent=2));print(json.dumps(result));return 0
if __name__=="__main__":raise SystemExit(main())
