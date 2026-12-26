#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual query-only process peak RSS, Linux KiB, owned bounded pages."""
import argparse,json,os,re,subprocess,time
from pathlib import Path
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True);p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--strace",default="strace");p.add_argument("--installed",action="store_true")
    a=p.parse_args();driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent;repo=Path(__file__).resolve().parents[2]
    src=repo/"dev/tests/fixtures/native_peak_rss/main.cpp";runtime=repo/"sdk/runtime"
    header=runtime/"include/cx/native_platform_linux.hpp"
    out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False);events=[];start=time.monotonic()
    flags=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",f"--sysroot={sdk/'sysroot'}",
           "--sdk-component=freestanding-runtime","-ffreestanding","-O0","-nostdinc","-nostdinc++"]
    def step(label,argv,expected=0,trace_set="execve"):
        trace=out/(label+".trace");t=time.monotonic()
        q=subprocess.run([a.strace,"-f","-qq","-v","-e","trace="+trace_set,"-s","8192","-o",str(trace),*map(str,argv)],
            cwd=out,env={**os.environ,"LC_ALL":"C","NO_COLOR":"1"},capture_output=True,timeout=180)
        events.append({"label":label,"argv":list(map(str,argv)),"rc":q.returncode,"elapsedSeconds":time.monotonic()-t})
        (out/(label+".stdout")).write_bytes(q.stdout);(out/(label+".stderr")).write_bytes(q.stderr)
        (out/"events.json").write_text(json.dumps(events,indent=2))
        raw=trace.read_text()
        assert re.findall(r'execve\("([^"]+)"',raw)==[str(argv[0])] and q.returncode==expected,(label,q.returncode,q.stderr)
        return raw,q
    providers=[]
    if not a.installed:
        provider=out/"platform.obj";deps=out/"platform.dependencies.json"
        source=runtime/"native_platform_linux.cpp"
        step("platform",[*flags,"-fno-exceptions","--dependency-facts="+str(deps),"-c",source,"-o",provider])
        d=json.loads(deps.read_text());actual={Path(x["path"]).resolve() for x in d["inputs"]}
        assert {source,runtime/"peak_rss_value.hpp",header}<=actual and d["accepted"] and d["objectBytes"]==provider.stat().st_size
        physical=subprocess.run(["/usr/bin/readelf","-W","-h","-S","-s","-r","-g",str(provider)],capture_output=True,check=True)
        (out/"platform.elf.txt").write_bytes(physical.stdout);providers.append(provider)
        overlay=out/"overlay";(overlay/"cx").mkdir(parents=True);(overlay/"cx/native_platform_linux.hpp").symlink_to(header)
        flags+=["-I",overlay]
    flags+=["-I",repo/"dev/src"]
    obj=out/"rss.obj";deps=out/"rss.dependencies.json"
    step("compile",[*flags,"--dependency-facts="+str(deps),"-c",src,"-o",obj])
    d=json.loads(deps.read_text());paths={Path(x["path"]).resolve() for x in d["inputs"]}
    wanted=header if not a.installed else sdk/"sysroot/usr/lib/cxc/freestanding-platform/include/cx/native_platform_linux.hpp"
    assert {src,repo/"dev/src/support/peak_rss.h",runtime/"peak_rss_value.hpp",wanted}<=paths
    assert d["accepted"] and d["complete"] and d["objectBytes"]==obj.stat().st_size
    assert not any(x.name=="resource.h" for x in paths)
    app=out/"rss.app";facts=out/"link.json"
    step("link",[*flags,*providers,obj,"--linker=cxclinker","--link-facts",facts,"-o",app])
    proof=json.loads(facts.read_text())["proof"]
    assert proof["accepted"] and proof["validatedImage"] and proof["sdkPlatformMembersDecoded"]==1
    assert proof["sdkPlatformMembersSelected"]==(1 if a.installed else 0)
    raw,q=step("target",[app],42,"execve,getrusage,mmap,munmap,setrlimit,prlimit64")
    reported=re.fullmatch(rb"rss (\d+) (\d+) (\d+)\n",q.stdout)
    assert reported and not q.stderr and "setrlimit(" not in raw and "prlimit64(" not in raw
    measured=[]
    for line in raw.splitlines():
        if "getrusage(" not in line:continue
        parsed=re.search(r"getrusage\(RUSAGE_SELF, \{.*ru_maxrss=(\d+).*\}\)\s*=\s*0$",line)
        assert parsed,line;measured.append(int(parsed[1]))
    assert len(measured)==3 and measured==sorted(measured) and measured==list(map(int,reported.groups()))
    mapped=[]
    for line in raw.splitlines():
        m=re.search(r"mmap\(NULL, (\d+), .*=\s*(0x[0-9a-f]+)$",line)
        if m and 8388608<=int(m[1])<=8454144:mapped.append((m[2],int(m[1])))
    (address,extent),=mapped
    assert re.search(r"munmap\("+address+r", "+str(extent)+r"\)\s*=\s*0$",raw,re.M)
    result={"scope":"actual-query-only-process-peak-rss","installed":a.installed,"actions":events,
            "providerBytes":providers[0].stat().st_size if providers else 0,"actualInputs":len(paths),"inputBytes":d["inputBytes"],
            "objectBytes":obj.stat().st_size,"actualQueries":len(measured),"actualPeakKiB":measured,
            "actualOwnedMappingBytes":extent,"actualTouchedBytes":8388608,"actualTouchedPages":2048,
            "mappingReleased":True,"link":proof,"elapsedSeconds":time.monotonic()-start}
    (out/"observation.json").write_text(json.dumps(result,indent=2));print(json.dumps(result));return 0
if __name__=="__main__":raise SystemExit(main())
