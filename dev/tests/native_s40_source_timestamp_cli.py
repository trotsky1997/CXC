#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual translation UTC stamp, shared calendar conversion, real query."""
import argparse,datetime,json,os,re,subprocess,time
from pathlib import Path
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True);p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--strace",default="strace");p.add_argument("--installed",action="store_true")
    a=p.parse_args();driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent;repo=Path(__file__).resolve().parents[2]
    src=repo/"dev/tests/fixtures/native_source_timestamp/main.cpp";runtime=repo/"sdk/runtime"
    header=runtime/"include/cx/native_platform_linux.hpp"
    out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False);events=[];start=time.monotonic()
    flags=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",f"--sysroot={sdk/'sysroot'}",
           "--sdk-component=freestanding-runtime","-ffreestanding","-O0","-nostdinc","-nostdinc++"]
    def step(label,argv,expected=0,trace_set="execve"):
        trace=out/(label+".trace");t=time.monotonic()
        q=subprocess.run([a.strace,"-f","-qq","-e","trace="+trace_set,"-s","8192","-o",str(trace),*map(str,argv)],
            cwd=out,env={**os.environ,"LC_ALL":"C","NO_COLOR":"1","TZ":"Pacific/Honolulu"},capture_output=True,timeout=180)
        events.append({"label":label,"argv":list(map(str,argv)),"rc":q.returncode,"elapsedSeconds":time.monotonic()-t})
        (out/(label+".stdout")).write_bytes(q.stdout);(out/(label+".stderr")).write_bytes(q.stderr)
        (out/"events.json").write_text(json.dumps(events,indent=2))
        raw=trace.read_text()
        assert re.findall(r'execve\("([^"]+)"',raw)==[str(argv[0])] and q.returncode==expected,(label,q.returncode,q.stderr)
        return raw,q
    objs=[];providers=[]
    if not a.installed:
        for label,source in (("platform",runtime/"native_platform_linux.cpp"),("affected-calendar",runtime/"calendar.cpp")):
            obj=out/(label+".obj");deps=out/(label+".dependencies.json")
            extra=["-I",runtime/"include"] if label=="affected-calendar" else []
            step(label,[*flags,*extra,"-fno-exceptions","--dependency-facts="+str(deps),"-c",source,"-o",obj])
            d=json.loads(deps.read_text());actual={Path(x["path"]).resolve() for x in d["inputs"]}
            required=runtime/("native_clock_linux.hpp" if label=="platform" else "calendar_math.hpp")
            assert {source,required}<=actual and d["accepted"] and d["objectBytes"]==obj.stat().st_size
            physical=subprocess.run(["/usr/bin/readelf","-W","-h","-S","-s","-r","-g",str(obj)],capture_output=True,check=True)
            (out/(label+".elf.txt")).write_bytes(physical.stdout);objs.append(obj)
            providers.append({"label":label,"bytes":obj.stat().st_size,"inputs":len(actual)})
        overlay=out/"overlay";(overlay/"cx").mkdir(parents=True);(overlay/"cx/native_platform_linux.hpp").symlink_to(header)
        flags+=["-I",overlay,"-DCX_SOURCE_TIMESTAMP_DIRECT=1"]
    flags+=["-I",repo/"dev/src"]
    obj=out/"stamp.obj";deps=out/"stamp.dependencies.json"
    step("compile",[*flags,"--dependency-facts="+str(deps),"-c",src,"-o",obj])
    d=json.loads(deps.read_text());paths={Path(x["path"]).resolve() for x in d["inputs"]}
    wanted=header if not a.installed else sdk/"sysroot/usr/lib/cxc/freestanding-platform/include/cx/native_platform_linux.hpp"
    assert {src,repo/"dev/src/support/source_timestamp.h",runtime/"calendar_math.hpp",wanted}<=paths
    assert d["accepted"] and d["complete"] and d["objectBytes"]==obj.stat().st_size
    assert not any(x.name in ("ctime","chrono") for x in paths)
    app=out/"stamp.app";facts=out/"link.json"
    step("link",[*flags,*objs,obj,"--linker=cxclinker","--link-facts",facts,"-o",app])
    proof=json.loads(facts.read_text())["proof"]
    assert proof["accepted"] and proof["validatedImage"] and proof["sdkPlatformMembersDecoded"]==1
    assert proof["sdkPlatformMembersSelected"]==(1 if a.installed else 0)
    raw,q=step("target",[app],42,"execve,clock_gettime,clock_settime")
    realtime=[];mono=0
    for line in raw.splitlines():
        if "clock_gettime(" not in line:continue
        parsed=re.search(r"clock_gettime\((CLOCK_MONOTONIC|CLOCK_REALTIME), \{tv_sec=(-?\d+), tv_nsec=(\d+)\}\)\s*=\s*0$",line)
        assert parsed,line
        assert 0<=int(parsed[3])<1000000000
        if parsed[1]=="CLOCK_REALTIME":realtime.append(int(parsed[2]))
        else:mono+=1
    assert len(realtime)==1 and mono==(0 if a.installed else 1) and "clock_settime(" not in raw and not q.stderr
    dt=datetime.datetime.fromtimestamp(realtime[0],datetime.timezone.utc)
    month="Jan Feb Mar Apr May Jun Jul Aug Sep Oct Nov Dec".split()[dt.month-1]
    expected=f"{month} {dt.day:2d} {dt.year:04d} {dt.hour:02d}:{dt.minute:02d}:{dt.second:02d}\n".encode()
    assert q.stdout==expected,(q.stdout,expected)
    result={"scope":"actual-source-utc-translation-timestamp","installed":a.installed,"actions":events,"providers":providers,
            "actualInputs":len(paths),"inputBytes":d["inputBytes"],"objectBytes":obj.stat().st_size,
            "actualRealtimeQueries":1,"affectedMonotonicQueries":mono,"actualStampBytes":len(q.stdout),
            "utcMatchesKernel":True,"timezoneIndependence":"explicit TZ=Pacific/Honolulu with UTC physical comparison",
            "link":proof,"elapsedSeconds":time.monotonic()-start}
    (out/"observation.json").write_text(json.dumps(result,indent=2));print(json.dumps(result));return 0
if __name__=="__main__":raise SystemExit(main())
