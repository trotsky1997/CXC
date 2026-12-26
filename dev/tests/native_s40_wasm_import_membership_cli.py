#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual Wasm option parser and concrete copied membership owner, ordinary Native."""
import argparse,json,os,re,subprocess,time
from pathlib import Path
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True);p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--strace",default="strace")
    a=p.parse_args();driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
    repo=Path(__file__).resolve().parents[2];source=Path(__file__).resolve().parent/"fixtures/native_wasm_import_membership/main.cpp"
    parser=repo/"dev/src/driver/wasm_link_options.cpp";header=repo/"dev/src/backend/options.h"
    out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False);start=time.monotonic();events=[]
    flags=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",f"--sysroot={sdk/'sysroot'}",
           "--sdk-component=freestanding-runtime","-ffreestanding","-O0","-nostdinc","-nostdinc++","-I",repo/"dev/src"]
    def run(label,args,status,trace_set="execve"):
        trace=out/(label+".trace");t=time.monotonic()
        q=subprocess.run([a.strace,"-f","-qq","-e","trace="+trace_set,"-s","8192","-o",str(trace),*map(str,args)],
            cwd=out,env={**os.environ,"LC_ALL":"C","NO_COLOR":"1"},capture_output=True,timeout=180,umask=0o077)
        events.append({"label":label,"rc":q.returncode,"argv":list(map(str,args)),"elapsedSeconds":time.monotonic()-t})
        (out/(label+".stdout")).write_bytes(q.stdout);(out/(label+".stderr")).write_bytes(q.stderr)
        (out/"events.json").write_text(json.dumps(events,indent=2));raw=trace.read_text()
        assert re.findall(r'execve\("([^"]+)"',raw)==[str(args[0])] and q.returncode==status,(label,q.returncode,q.stderr)
        return raw,q
    objs=[];sizes=[];counts=[]
    for label,src in (("parser",parser),("consumer",source)):
        obj=out/(label+".obj");deps=out/(label+".dependencies.json");diag=out/(label+".diagnostic.json")
        run(label,[*flags,"--dependency-facts="+str(deps),"--diagnostic-facts="+str(diag),"-c",src,"-o",obj],0)
        d=json.loads(deps.read_text());paths={Path(x["path"]).resolve() for x in d["inputs"]}
        expected=sdk/"sysroot/usr/lib/cxc/freestanding-memory/include"
        assert d["accepted"] and d["complete"] and d["objectBytes"]==obj.stat().st_size
        assert {src,header,expected/"unordered_set",expected/"cx/unordered_set.hpp",expected/"cx/unordered_table.hpp"}<=paths
        assert all(x.is_relative_to(repo/"dev/src") or x==source or x.is_relative_to(sdk) for x in paths)
        objs.append(obj);sizes.append(obj.stat().st_size);counts.append(len(paths))
    exe=out/"imports.app";facts=out/"link.json"
    run("link",[*flags,*objs,"--linker=cxclinker","--link-facts",facts,"-o",exe],0)
    proof=json.loads(facts.read_text())["proof"];assert proof["accepted"] and proof["validatedImage"]
    assert proof["sdkMemoryMembersSelected"]==1 and proof["sdkStdexceptMembersSelected"]==1
    raw,q=run("target",[exe],42,"execve,mmap,munmap,write")
    assert q.stdout==b"duplicate-begin\nduplicate-end\nparsed 6 1 imports 3 4\n" and not q.stderr
    maps=unmaps=0;live={};duplicate_maps=0;inside=False;markers=0
    for ln in raw.splitlines():
        if 'write(1, "duplicate-begin' in ln:inside=True;markers+=1
        if 'write(1, "duplicate-end' in ln:inside=False;markers+=1
        m=re.search(r"\bmmap\(NULL, (\d+), PROT_READ\|PROT_WRITE, MAP_PRIVATE\|MAP_ANONYMOUS, -1, 0\)\s+= (0x[0-9a-f]+)",ln)
        if m:
            extent,address=int(m[1]),m[2];assert address not in live;live[address]=extent;maps+=1
            if inside:duplicate_maps+=1
        m=re.search(r"\bmunmap\((0x[0-9a-f]+), (\d+)\)\s+= 0$",ln)
        if m:
            address,extent=m[1],int(m[2]);assert live.pop(address,None)==extent;unmaps+=1
    assert markers==2 and duplicate_maps==0,(markers,duplicate_maps)
    assert maps==unmaps+1 and list(live.values())==[1048576],(maps,unmaps,live)
    result={"scope":"actual-native-wasm-import-membership","actions":events,"objectBytes":sizes,"actualInputs":counts,
            "link":proof,"physicalMaps":maps,"physicalReleases":unmaps,"duplicateInsertMaps":duplicate_maps,
            "remaining":live,"elapsedSeconds":time.monotonic()-start}
    (out/"observation.json").write_text(json.dumps(result,indent=2));print(json.dumps(result));return 0
if __name__=="__main__":raise SystemExit(main())
