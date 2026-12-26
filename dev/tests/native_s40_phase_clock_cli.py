#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual monotonic phase clock, prior clock ABI reuse and exact query timing."""
import argparse,json,os,re,subprocess,time
from pathlib import Path
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True);p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--strace",default="strace");p.add_argument("--installed",action="store_true")
    a=p.parse_args();driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent;repo=Path(__file__).resolve().parents[2]
    src=repo/"dev/tests/fixtures/native_phase_clock/main.cpp";runtime=repo/"sdk/runtime"
    header=runtime/"include/cx/native_platform_linux.hpp"
    out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False);events=[];start=time.monotonic()
    flags=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",f"--sysroot={sdk/'sysroot'}",
           "--sdk-component=freestanding-runtime","-ffreestanding","-O0","-nostdinc","-nostdinc++"]
    def step(label,argv,expected=0,trace_set="execve"):
        trace=out/(label+".trace");t=time.monotonic()
        q=subprocess.run([a.strace,"-f","-qq","-e","trace="+trace_set,"-s","8192","-o",str(trace),*map(str,argv)],
            cwd=out,env={**os.environ,"LC_ALL":"C","NO_COLOR":"1"},capture_output=True,timeout=180)
        events.append({"label":label,"argv":list(map(str,argv)),"rc":q.returncode,"elapsedSeconds":time.monotonic()-t})
        (out/(label+".stdout")).write_bytes(q.stdout);(out/(label+".stderr")).write_bytes(q.stderr)
        (out/"events.json").write_text(json.dumps(events,indent=2))
        raw=trace.read_text()
        assert re.findall(r'execve\("([^"]+)"',raw)==[str(argv[0])] and q.returncode==expected,(label,q.returncode,q.stderr)
        return raw,q
    objs=[];providers=[]
    if not a.installed:
        for label,source in (("platform",runtime/"native_platform_linux.cpp"),("existing-clocks",runtime/"clocks.cpp")):
            obj=out/(label+".obj");deps=out/(label+".dependencies.json")
            step(label,[*flags,"-fno-exceptions","--dependency-facts="+str(deps),"-c",source,"-o",obj])
            d=json.loads(deps.read_text());actual={Path(x["path"]).resolve() for x in d["inputs"]}
            assert {source,runtime/"native_clock_linux.hpp",runtime/"clock_nanoseconds.hpp"}<=actual
            assert d["accepted"] and d["objectBytes"]==obj.stat().st_size
            physical=subprocess.run(["/usr/bin/readelf","-W","-h","-S","-s","-r","-g",str(obj)],capture_output=True,check=True)
            (out/(label+".elf.txt")).write_bytes(physical.stdout);objs.append(obj)
            providers.append({"label":label,"bytes":obj.stat().st_size,"inputs":len(actual)})
        overlay=out/"overlay";(overlay/"cx").mkdir(parents=True);(overlay/"cx/native_platform_linux.hpp").symlink_to(header)
        flags+=["-I",overlay,"-DCX_PHASE_CLOCK_DIRECT=1"]
    flags+=["-I",repo/"dev/src"]
    obj=out/"phase.obj";deps=out/"phase.dependencies.json"
    step("compile",[*flags,"--dependency-facts="+str(deps),"-c",src,"-o",obj])
    d=json.loads(deps.read_text());paths={Path(x["path"]).resolve() for x in d["inputs"]}
    wanted=header if not a.installed else sdk/"sysroot/usr/lib/cxc/freestanding-platform/include/cx/native_platform_linux.hpp"
    assert {src,repo/"dev/src/support/phase_clock.h",runtime/"clock_nanoseconds.hpp",wanted}<=paths
    assert d["accepted"] and d["complete"] and d["objectBytes"]==obj.stat().st_size and not any(x.name=="chrono" for x in paths)
    app=out/"phase.app";facts=out/"link.json"
    step("link",[*flags,*objs,obj,"--linker=cxclinker","--link-facts",facts,"-o",app])
    proof=json.loads(facts.read_text())["proof"]
    assert proof["accepted"] and proof["validatedImage"] and proof["sdkPlatformMembersDecoded"]==1
    assert proof["sdkPlatformMembersSelected"]==(1 if a.installed else 0)
    raw,q=step("target",[app],42,"execve,clock_gettime,clock_settime")
    duration=re.fullmatch(rb"phase (\d+)\n",q.stdout)
    assert duration and not q.stderr and "clock_settime(" not in raw
    mono=[];realtime=0
    for line in raw.splitlines():
        if "clock_gettime(" not in line:continue
        parsed=re.search(r"clock_gettime\((CLOCK_MONOTONIC|CLOCK_REALTIME), \{tv_sec=(\d+), tv_nsec=(\d+)\}\)\s*=\s*0$",line)
        assert parsed,line
        ns=int(parsed[2])*1000000000+int(parsed[3])
        assert int(parsed[3])<1000000000
        if parsed[1]=="CLOCK_MONOTONIC":mono.append(ns)
        else:realtime+=1
    assert len(mono)==(4 if a.installed else 5) and realtime==(0 if a.installed else 1)
    assert mono==sorted(mono) and mono[-2]>mono[-3] and int(duration[1])==mono[-2]-mono[-3]
    result={"scope":"actual-query-only-phase-clock","installed":a.installed,"actions":events,"providers":providers,
            "actualInputs":len(paths),"inputBytes":d["inputBytes"],"objectBytes":obj.stat().st_size,
            "monotonicQueries":len(mono),"affectedExistingRealtimeQueries":realtime,"measuredDeltaNs":int(duration[1]),
            "link":proof,"elapsedSeconds":time.monotonic()-start}
    (out/"observation.json").write_text(json.dumps(result,indent=2));print(json.dumps(result));return 0
if __name__=="__main__":raise SystemExit(main())
