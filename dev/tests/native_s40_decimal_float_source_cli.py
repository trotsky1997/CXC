#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual source-owned Native decimal conversion provider plus binary boundaries."""
import argparse,json,os,re,subprocess,time
from pathlib import Path
def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("--compiler",type=Path,required=True);p.add_argument("--directory",type=Path,required=True)
    a=p.parse_args();driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent;out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
    repo=Path(__file__).resolve().parents[2];source=repo/"sdk/runtime/float_parse.cpp";fixture=Path(__file__).resolve().parent/"fixtures/native_selected_decimal_float/main.cpp"
    overlay=out/"overlay";(overlay/"cx").mkdir(parents=True)
    headers=[repo/"sdk/runtime/include/cx"/x for x in ("float_parse.hpp","math_binary.hpp")]
    for header in headers:(overlay/"cx"/header.name).symlink_to(header)
    errno=sdk/"sysroot/usr/lib/cxc/freestanding-errno/include/cx/errno.hpp"
    assert errno.is_file()
    flags=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",f"--sysroot={sdk/'sysroot'}","-O0","-ffreestanding","--sdk-component=freestanding-runtime","-I",overlay]
    rows=[]
    def run(label,argv,expected):
        start=time.monotonic_ns();trace=out/(label+".trace")
        q=subprocess.run(["strace","-f","-qq","-e","trace=execve,execveat,connect","-s","8192","-o",str(trace),*map(str,argv)],cwd=out,env={**os.environ,"LC_ALL":"C","NO_COLOR":"1"},capture_output=True,timeout=180)
        elapsed=time.monotonic_ns()-start;(out/(label+".stdout")).write_bytes(q.stdout);(out/(label+".stderr")).write_bytes(q.stderr)
        raw=trace.read_text();executed=re.findall(r'execve\("([^"]+)"',raw)
        rows.append({"label":label,"argv":list(map(str,argv)),"rc":q.returncode,"elapsedNs":elapsed,"executed":executed});(out/"observations.json").write_text(json.dumps(rows,indent=2))
        assert executed==[str(argv[0])] and "execveat(" not in raw and "connect(" not in raw
        assert q.returncode==expected,(label,q.returncode,q.stderr)
        return q
    objs=[]
    for label,src in (("provider",source),("consumer",fixture)):
        obj=out/(label+".obj");dep=out/(label+".dependencies.json");typed=out/(label+".typed.json")
        run(label,[*flags,f"--dependency-facts={dep}",f"--typed-facts={typed}","-c",src,"-o",obj],0)
        d=json.loads(dep.read_text());t=json.loads(typed.read_text());paths={Path(x["path"]).resolve() for x in d["inputs"]}
        assert d["accepted"] and d["complete"] and d["objectBytes"]==obj.stat().st_size and src in paths and errno in paths
        assert headers[0] in paths and (label!="provider" or headers[1] in paths)
        assert t["accepted"] and t["safety"]=="ordinary-native" and obj.read_bytes().startswith(b"\x7fELF")
        objs.append(obj)
        if label=="provider":
            # Physical symbol/relocation inventory from actual object, not guessed archive rules.
            q=subprocess.run(["readelf","-Ws","-rW","-SW",str(obj)],capture_output=True,text=True,check=True)
            (out/"provider.readelf").write_text(q.stdout)
            for symbol in ("strtod","strtof","atof"):
                assert re.search(r"\bFUNC\s+GLOBAL\s+DEFAULT\s+\d+\s+"+symbol+r"$",q.stdout,re.M),symbol
    app=out/"decimal.app";link=out/"link.json"
    run("link",[*flags,*objs,"--linker=cxclinker","--link-facts",link,"-o",app],0)
    proof=json.loads(link.read_text())["proof"];assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"] and proof["executableBytes"]==app.stat().st_size
    assert proof["sdkErrnoMembersSelected"]==1 and proof["sdkOutputMembersSelected"]==1
    q=run("target",[app],42)
    assert q.stdout==b"NATIVE_DECIMAL_FLOAT_PASS controls=14 binary32=3 binary64=10 atof=1\n" and not q.stderr
    print("S40_NATIVE_DECIMAL_FLOAT_SOURCE_PASS actions="+str(len(rows)))
if __name__=="__main__":main()
