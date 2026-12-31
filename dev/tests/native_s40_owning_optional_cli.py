#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual selected owning optional lifetime, typed rollback, physical owner and refusal."""
import argparse,json,os,re,subprocess,time,resource
from pathlib import Path
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True);p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--strace",default="strace");p.add_argument("--installed",action="store_true")
    a=p.parse_args();driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
    repo=Path(__file__).resolve().parents[2];fixture=Path(__file__).resolve().parent/"fixtures/native_owning_optional"
    out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False);events=[];start=time.monotonic()
    roots={"optional":repo/"sdk/native-minimal/freestanding-memory/include/optional",
           "cx/optional.hpp":repo/"sdk/runtime/include/cx/optional.hpp",
           "cx/native_optional.hpp":repo/"sdk/runtime/include/cx/native_optional.hpp"}
    selected=sdk/"sysroot/usr/lib/cxc/freestanding-memory/include"
    flags=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",f"--sysroot={sdk/'sysroot'}",
           "--sdk-component=freestanding-runtime","-ffreestanding","-O0","-nostdinc","-nostdinc++"]
    if a.installed:expected={selected/x for x in roots}
    else:
        overlay=out/"overlay";(overlay/"cx").mkdir(parents=True)
        for dest,source in roots.items():(overlay/dest).symlink_to(source)
        expected=set(roots.values());flags+=["-I",overlay]
    resource.setrlimit(resource.RLIMIT_CORE,(0,0))
    def run(label,args,status,trace_set="execve"):
        trace=out/(label+".trace");t=time.monotonic()
        q=subprocess.run([a.strace,"-f","-qq","-e","trace="+trace_set,"-s","8192","-o",str(trace),*map(str,args)],
            cwd=out,env={**os.environ,"LC_ALL":"C","NO_COLOR":"1"},capture_output=True,timeout=180,umask=0o077)
        events.append({"label":label,"rc":q.returncode,"argv":list(map(str,args)),"elapsedSeconds":time.monotonic()-t})
        (out/(label+".stdout")).write_bytes(q.stdout);(out/(label+".stderr")).write_bytes(q.stderr)
        (out/"events.json").write_text(json.dumps(events,indent=2))
        raw=trace.read_text()
        assert re.findall(r'execve\("([^"]+)"',raw)==[str(args[0])]
        assert q.returncode==status,(label,q.returncode,q.stderr)
        return raw,q
    obj=out/"owner.obj";dep=out/"dependencies.json"
    run("compile",[*flags,"--dependency-facts="+str(dep),"-c",fixture/"main.cpp","-o",obj],0)
    d=json.loads(dep.read_text());paths={Path(x["path"]).resolve() for x in d["inputs"]}
    assert d["accepted"] and d["complete"] and d["objectBytes"]==obj.stat().st_size
    assert {x.resolve() for x in expected}<=paths
    exe=out/"owner.app";facts=out/"link.json"
    run("link",[*flags,obj,"--linker=cxclinker","--link-facts",facts,"-o",exe],0)
    proof=json.loads(facts.read_text())["proof"];assert proof["accepted"] and proof["validatedImage"]
    assert proof["sdkMemoryMembersSelected"]==1 and proof["sdkStdexceptMembersSelected"]==1
    raw,q=run("target",[exe],42,"execve,mmap,munmap")
    assert not q.stdout and not q.stderr
    maps=unmaps=0;live={}
    for ln in raw.splitlines():
        m=re.search(r"\bmmap\(NULL, (\d+), PROT_READ\|PROT_WRITE, MAP_PRIVATE\|MAP_ANONYMOUS, -1, 0\)\s+= (0x[0-9a-f]+)",ln)
        if m:
            extent,address=int(m[1]),m[2];assert address not in live;live[address]=extent;maps+=1
        m=re.search(r"\bmunmap\((0x[0-9a-f]+), (\d+)\)\s+= 0$",ln)
        if m:
            address,extent=m[1],int(m[2]);assert live.pop(address,None)==extent;unmaps+=1
    assert maps==unmaps+1 and list(live.values())==[1048576],(maps,unmaps,live)
    prior=obj.read_bytes()
    if not a.installed:
        raw,_=run("empty-deref",[exe,"empty"],-4,"execve")
        assert "SIGILL" in raw
        for name in ("incompatible_fallback","throwing_move"):
            bad=out/(name+".obj");diag=out/(name+".diagnostic.json")
            run(name,[*flags,"--diagnostic-facts="+str(diag),"-c",fixture/(name+".cpp"),"-o",bad],1)
            report=json.loads(diag.read_text())
            assert not report["accepted"] and report["diagnostics"] and not bad.exists() and obj.read_bytes()==prior
    report={"scope":"actual-native-scoped-owning-optional","installed":a.installed,"actions":events,
            "objectBytes":obj.stat().st_size,"actualInputCount":len(paths),"link":proof,"physicalMaps":maps,"physicalReleases":unmaps,
            "remaining":live,"elapsedSeconds":time.monotonic()-start}
    (out/"observation.json").write_text(json.dumps(report,indent=2));print(json.dumps(report));return 0
if __name__=="__main__":raise SystemExit(main())
