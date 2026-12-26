#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual counted suffix and real CX codec production padding helper."""
import argparse,json,os,re,resource,subprocess,time
from pathlib import Path
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True);p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--cx-source",type=Path,required=True);p.add_argument("--strace",default="strace")
    p.add_argument("--installed",action="store_true")
    a=p.parse_args();driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
    cx=a.cx_source.resolve(strict=True);helper=cx/"src/codec_padding.hpp";assert helper.is_file()
    repo=Path(__file__).resolve().parents[2];source=Path(__file__).resolve().parent/"fixtures/native_view_suffix/main.cpp"
    out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False);events=[];start=time.monotonic()
    resource.setrlimit(resource.RLIMIT_CORE,(0,0))
    header=repo/"sdk/runtime/include/cx/native_string_view.hpp"
    installed=sdk/"sysroot/usr/lib/cxc/freestanding-headers/include/cx/native_string_view.hpp"
    flags=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",f"--sysroot={sdk/'sysroot'}",
           "--sdk-component=freestanding-runtime","-ffreestanding","-O0","-nostdinc","-nostdinc++","-I",cx/"src"]
    if not a.installed:
        overlay=out/"overlay";(overlay/"cx").mkdir(parents=True)
        (overlay/"cx/native_string_view.hpp").symlink_to(header);flags+=["-I",overlay]
    def run(label,args,status,trace_set="execve"):
        trace=out/(label+".trace");t=time.monotonic()
        q=subprocess.run([a.strace,"-f","-qq","-e","trace="+trace_set,"-s","8192","-o",str(trace),*map(str,args)],
            cwd=out,env={**os.environ,"LC_ALL":"C","NO_COLOR":"1"},capture_output=True,timeout=180,umask=0o077)
        events.append({"label":label,"rc":q.returncode,"argv":list(map(str,args)),"elapsedSeconds":time.monotonic()-t})
        (out/(label+".stdout")).write_bytes(q.stdout);(out/(label+".stderr")).write_bytes(q.stderr)
        (out/"events.json").write_text(json.dumps(events,indent=2));raw=trace.read_text()
        assert re.findall(r'execve\("([^"]+)"',raw)==[str(args[0])] and q.returncode==status,(label,q.returncode,q.stderr)
        return raw,q
    obj=out/"suffix.obj";dep=out/"dependencies.json";diag=out/"diagnostic.json"
    run("compile",[*flags,"--dependency-facts="+str(dep),"--diagnostic-facts="+str(diag),"-c",source,"-o",obj],0)
    d=json.loads(dep.read_text());paths={Path(x["path"]).resolve() for x in d["inputs"]}
    expected=installed if a.installed else header
    assert d["accepted"] and d["complete"] and d["objectBytes"]==obj.stat().st_size
    assert {source,helper,expected}<=paths and all(x in {source,helper,expected} or x.is_relative_to(sdk) for x in paths)
    exe=out/"suffix.app";facts=out/"link.json"
    run("link",[*flags,obj,"--linker=cxclinker","--link-facts",facts,"-o",exe],0)
    proof=json.loads(facts.read_text())["proof"];assert proof["accepted"] and proof["validatedImage"]
    raw,q=run("target",[exe],42,"execve,mmap,munmap,brk")
    assert not q.stdout and not q.stderr and not re.search(r"\b(?:mmap|munmap|brk)\(",raw),raw
    if not a.installed:
        raw,_=run("invalid-null-suffix",[exe,"bad"],-4)
        assert "SIGILL" in raw
    result={"scope":"actual-native-counted-string-view-suffix","installed":a.installed,"actions":events,
            "objectBytes":obj.stat().st_size,"actualInputs":len(paths),"link":proof,
            "runtimeAllocationCalls":0,"elapsedSeconds":time.monotonic()-start}
    (out/"observation.json").write_text(json.dumps(result,indent=2));print(json.dumps(result));return 0
if __name__=="__main__":raise SystemExit(main())
