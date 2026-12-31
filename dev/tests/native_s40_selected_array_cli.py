#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Selected fixed array ABI, lifetimes, equality and integral lexicographic ordering."""
import argparse,json,os,re,subprocess,time
from pathlib import Path

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True)
    p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--installed",action="store_true")
    p.add_argument("--strace",default="strace")
    a=p.parse_args()
    driver=a.compiler.resolve(strict=True); sdk=driver.parent.parent
    repo=Path(__file__).resolve().parents[2]
    fixture=Path(__file__).resolve().parent/"fixtures/native_selected_array"
    selected=sdk/"sysroot/usr/lib/cxc/freestanding-headers/include"
    header=selected/"cx/array.hpp" if a.installed else repo/"sdk/runtime/include/cx/array.hpp"
    wrapper=selected/"array" if a.installed else repo/"sdk/native-minimal/freestanding-headers/include/array"
    assert header.is_file() and wrapper.is_file()
    out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
    flags=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
           f"--sysroot={sdk/'sysroot'}","-O0","-ffreestanding","--sdk-component=freestanding-runtime"]
    if not a.installed:
        overlay=out/"overlay";(overlay/"cx").mkdir(parents=True)
        (overlay/"array").symlink_to(wrapper)
        (overlay/"cx/array.hpp").symlink_to(header)
        flags+=["-I",overlay]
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
    objects=[]
    for label in ("provider","main"):
        obj=out/(label+".obj");dep=out/(label+".dependencies.json");typed=out/(label+".typed.json")
        step(label+"-compile",[*flags,f"--dependency-facts={dep}",f"--typed-facts={typed}","-c",fixture/(label+".cpp"),"-o",obj],0)
        d=json.loads(dep.read_text());t=json.loads(typed.read_text())
        assert d["accepted"] and d["complete"] and d["objectBytes"]==obj.stat().st_size
        assert t["accepted"] and t["safety"]=="ordinary-native"
        paths={Path(i["path"]).resolve() for i in d["inputs"]}
        assert header.resolve() in paths and wrapper.resolve() in paths
        assert obj.read_bytes().startswith(b"\x7fELF")
        objects.append(obj)
    exe=out/"array.app";link=out/"link.json"
    step("internal-link",[*flags,*objects,"--linker=cxclinker","--link-facts",link,"-o",exe],0)
    proof=json.loads(link.read_text())["proof"]
    assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"]
    assert proof["executableBytes"]==exe.stat().st_size and exe.read_bytes().startswith(b"\x7fELF")
    step("target",[exe],42)
    checked=out/"checked.obj";app=out/"checked.app"
    step("at-compile",[*flags,"-c",fixture/"at.cpp","-o",checked],0)
    step("at-link",[*flags,checked,"--linker=cxclinker","-o",app],0)
    step("at-target",[app],42)
    # The original get<0> case is now admitted. Preserve its exact input
    # and test the first out-of-range index separately.
    first=out/"first.obj";first_app=out/"first.app"
    step("get-compile",[*flags,"-c",fixture/"get_unavailable.cpp","-o",first],0)
    step("get-link",[*flags,first,"--linker=cxclinker","-o",first_app],0)
    step("get-target",[first_app],1)
    for label in ("at_unavailable","get_out_of_bounds","reverse_unavailable","comparison_unavailable","too_many"):
        obj=out/(label+".obj");diag=out/(label+".diagnostic.json")
        # No implicit trapping fallback in the no-exception profile.
        limited=["-fno-exceptions"] if label=="at_unavailable" else []
        step(label,[*flags,*limited,f"--diagnostic-facts={diag}","-c",fixture/(label+".cpp"),"-o",obj],1)
        assert not obj.exists()
        d=json.loads(diag.read_text());assert not d["accepted"] and d["complete"]
        assert any(row["stage"]=="semantic" for row in d["diagnostics"]),d
        if label=="comparison_unavailable":
            assert any("comparison" in row["message"] for row in d["diagnostics"]),d
    strict=out/"strict.obj";safety=out/"strict.safety.jsonl";diag=out/"strict.diagnostic.json"
    step("strict-wrapper",[*flags,"--strict",f"--safety-report={safety}",f"--diagnostic-facts={diag}","-c",fixture/"strict_wrapper.cpp","-o",strict],1)
    assert not strict.exists()
    if safety.exists():
        records=[json.loads(line) for line in safety.read_text().splitlines() if line.strip()]
        assert records and not records[-1]["accepted"]
    d=json.loads(diag.read_text());assert not d["accepted"]
    assert any(row["stage"]=="strict" for row in d["diagnostics"]),d
    print(f"S40_SELECTED_NATIVE_ARRAY_PASS observations={len(observations)} installed={a.installed}")
if __name__=="__main__":main()
