#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual scoped Native stable-node association, collision/rollback and production set owner."""
import argparse,json,os,re,subprocess,time
from pathlib import Path
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True)
    p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--strace",default="strace")
    a=p.parse_args(); driver=a.compiler.resolve(strict=True); sdk=driver.parent.parent
    out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
    start=time.monotonic(); events=[]
    src=Path(__file__).resolve().parent/"fixtures/native_bounded_hash_owner/main.cpp"
    header=Path(__file__).resolve().parent.parent/"src/support/bounded_hash_owner.h"
    env={**os.environ,"LC_ALL":"C","NO_COLOR":"1"}
    def run(label,args,expected,trace="execve"):
        path=out/(label+".trace"); t=time.monotonic()
        q=subprocess.run([a.strace,"-f","-qq","-e","trace="+trace,"-s","8192","-o",str(path),*map(str,args)],
                         cwd=out,env=env,capture_output=True,timeout=180,umask=0o077)
        raw=path.read_text()
        (out/(label+".stdout")).write_bytes(q.stdout);(out/(label+".stderr")).write_bytes(q.stderr)
        events.append({"label":label,"rc":q.returncode,"elapsedSeconds":time.monotonic()-t,
                       "argv":list(map(str,args))})
        (out/"events.json").write_text(json.dumps(events,indent=2))
        assert re.findall(r'execve\("([^"]+)"',raw)==[str(args[0])] and q.returncode==expected,(label,q.returncode,q.stderr)
        return q,raw
    flags=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
           f"--sysroot={sdk/'sysroot'}","--sdk-component=freestanding-runtime","-ffreestanding","-O0","-nostdinc","-nostdinc++"]
    obj=out/"owner.obj";deps=out/"dependencies.json";diag=out/"diagnostic.json"
    run("compile",[*flags,f"--dependency-facts={deps}",f"--diagnostic-facts={diag}","-c",src,"-o",obj],0)
    d=json.loads(deps.read_text());assert d["accepted"] and d["complete"] and d["objectBytes"]==obj.stat().st_size
    paths={Path(i["path"]).resolve() for i in d["inputs"]}
    assert {src,header}<=paths and all(x in {src,header} or x.is_relative_to(sdk) for x in paths)
    exe=out/"owner.app";link=out/"link.json"
    run("link",[*flags,obj,"--linker=cxclinker","--link-facts",link,"-o",exe],0)
    proof=json.loads(link.read_text())["proof"]
    assert proof["accepted"] and proof["validatedImage"] and proof["executableBytes"]==exe.stat().st_size
    assert proof["sdkStdexceptMembersSelected"]==1 and proof["sdkOutputMembersSelected"]==1
    q,raw=run("target",[exe],42,"execve,mmap,munmap,write")
    assert not q.stderr
    m=re.fullmatch(rb"set (\d+) 1 6 1\ncluster (\d+) 4 5 1\nrollback 2 2\n",q.stdout)
    assert m and int(m[1])>6 and int(m[2])>=20,q.stdout
    live={};maps=0;unmaps=0
    for line in raw.splitlines():
        a1=re.search(r"\bmmap\(NULL, (\d+), PROT_READ\|PROT_WRITE, MAP_PRIVATE\|MAP_ANONYMOUS, -1, 0\)\s+= (0x[0-9a-f]+)",line)
        if a1:
            extent,address=int(a1[1]),a1[2];assert address not in live
            live[address]=extent;maps+=1
        a2=re.search(r"\bmunmap\((0x[0-9a-f]+), (\d+)\)\s+= 0$",line)
        if a2:
            address,extent=a2[1],int(a2[2]);assert live.pop(address,None)==extent;unmaps+=1
    assert list(live.values())==[1048576] and maps==unmaps+1,(maps,unmaps,live)
    report={"scope":"actual-scoped-ordinary-native-bounded-hash-owner","fullNativeStrictSelfBootstrapAccepted":False,
            "actions":events,"objectBytes":obj.stat().st_size,"actualInputs":len(paths),"link":proof,
            "setProbeSteps":int(m[1]),"clusterProbeSteps":int(m[2]),"physicalMaps":maps,"physicalReleases":unmaps,
            "remaining":live,"elapsedSeconds":time.monotonic()-start}
    (out/"observation.json").write_text(json.dumps(report,indent=2));print(json.dumps(report))
    return 0
if __name__=="__main__":raise SystemExit(main())
