#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual Native declaration-only iosfwd and selected owning string identity."""
import argparse,json,os,re,subprocess,time
from pathlib import Path

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True)
    p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--installed",action="store_true")
    p.add_argument("--strace",default="strace")
    a=p.parse_args()
    driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
    repo=Path(__file__).resolve().parents[2]
    fixture=Path(__file__).resolve().parent/"fixtures/native_selected_iosfwd"
    selected=sdk/"sysroot/usr/lib/cxc/freestanding-headers/include"
    string=sdk/"sysroot/usr/lib/cxc/freestanding-string/include/string"
    header=selected/"cx/iosfwd_declarations.hpp" if a.installed else repo/"sdk/runtime/include/cx/iosfwd_declarations.hpp"
    assert header.is_file() and string.is_file()
    out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
    flags=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
           f"--sysroot={sdk/'sysroot'}","-O0","-ffreestanding","--sdk-component=freestanding-runtime"]
    if not a.installed: flags+=["-DCX_IOSFWD_SOURCE_PROBE=1"]
    env={**os.environ,"LC_ALL":"C","NO_COLOR":"1"}
    observations=[]
    def step(label,argv,expected):
        t=time.monotonic_ns();trace=out/(label+".trace")
        proc=subprocess.run([a.strace,"-f","-qq","-e","trace=execve,execveat,connect","-s","8192","-o",str(trace),*map(str,argv)],
                            cwd=out,env=env,capture_output=True,text=True,timeout=120)
        elapsed=time.monotonic_ns()-t
        (out/(label+".stdout")).write_text(proc.stdout);(out/(label+".stderr")).write_text(proc.stderr)
        raw=trace.read_text();executed=re.findall(r'execve\("([^"]+)"',raw)
        observations.append({"label":label,"argv":list(map(str,argv)),"rc":proc.returncode,"elapsedNs":elapsed,"executed":executed})
        (out/"observations.json").write_text(json.dumps(observations,indent=2))
        assert executed==[str(argv[0])] and "execveat(" not in raw and "connect(" not in raw
        assert proc.returncode==expected,(label,proc.returncode,proc.stderr)
        return proc
    objects=[]
    for label in ("before","after"):
        obj=out/(label+".obj");dep=out/(label+".dependencies.json");typed=out/(label+".typed.json")
        step(label+"-compile",[*flags,f"--dependency-facts={dep}",f"--typed-facts={typed}","-c",fixture/(label+".cpp"),"-o",obj],0)
        d=json.loads(dep.read_text());t=json.loads(typed.read_text())
        assert d["accepted"] and d["complete"] and d["objectBytes"]==obj.stat().st_size
        assert t["accepted"] and t["safety"]=="ordinary-native"
        paths={Path(i["path"]).resolve() for i in d["inputs"]}
        assert header.resolve() in paths and string.resolve() in paths
        if a.installed: assert (selected/"iosfwd").resolve() in paths
        assert obj.read_bytes().startswith(b"\x7fELF")
        objects.append(obj)
    exe=out/"iosfwd.app";link=out/"link.json"
    step("internal-link",[*flags,*objects,"--linker=cxclinker","--link-facts",link,"-o",exe],0)
    proof=json.loads(link.read_text())["proof"]
    assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"]
    assert proof["executableBytes"]==exe.stat().st_size and exe.read_bytes().startswith(b"\x7fELF")
    step("target",[exe],42)
    for label in ("incomplete_object","incomplete_member"):
        obj=out/(label+".obj");diag=out/(label+".diagnostic.json")
        step(label,[*flags,f"--diagnostic-facts={diag}","-c",fixture/(label+".cpp"),"-o",obj],1)
        assert not obj.exists()
        d=json.loads(diag.read_text());assert not d["accepted"] and d["complete"]
        assert any(row["stage"]=="semantic" for row in d["diagnostics"]),d
    strict=out/"strict.obj";safety=out/"strict.safety.jsonl";diag=out/"strict.diagnostic.json"
    step("strict-pointer",[*flags,"--strict",f"--safety-report={safety}",f"--diagnostic-facts={diag}","-c",fixture/"strict_pointer.cpp","-o",strict],1)
    assert not strict.exists()
    if safety.exists():
        records=[json.loads(line) for line in safety.read_text().splitlines() if line.strip()]
        assert records and not records[-1]["accepted"]
    if diag.exists():
        d=json.loads(diag.read_text());assert not d["accepted"]
        assert any(row["stage"]=="strict" and row.get("location") and Path(row["location"]["file"]).name=="strict_pointer.cpp" for row in d["diagnostics"]),d
    print(f"S40_SELECTED_NATIVE_IOSFWD_PASS observations={len(observations)} installed={a.installed}")
if __name__=="__main__":main()
