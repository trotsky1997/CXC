#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual Native list ABI, backing lifetime and scoped unsupported controls."""
import argparse,json,os,re,subprocess,time
from pathlib import Path

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True)
    p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--installed",action="store_true",help="use actual selected installed header only")
    p.add_argument("--strace",default="strace")
    a=p.parse_args()
    driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
    repo=Path(__file__).resolve().parents[2]
    fixture=Path(__file__).resolve().parent/"fixtures/native_selected_initializer_list"
    include=repo/"sdk/native-minimal/freestanding-headers/include"
    selected=sdk/"sysroot/usr/lib/cxc/freestanding-headers/include/initializer_list"
    header=selected if a.installed else include/"initializer_list"
    assert header.is_file()
    out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
    flags=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
           f"--sysroot={sdk/'sysroot'}","-O0"]
    if a.installed:flags+=["-ffreestanding","--sdk-component=freestanding-runtime"]
    else:flags+=["-I",include]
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
    for label in ("provider","main"):
        obj=out/(label+".obj");dep=out/(label+".dependencies.json");typed=out/(label+".typed.json")
        step(label+"-compile",[*flags,f"--dependency-facts={dep}",f"--typed-facts={typed}","-c",fixture/(label+".cpp"),"-o",obj],0)
        d=json.loads(dep.read_text());t=json.loads(typed.read_text())
        assert d["accepted"] and d["complete"] and d["objectBytes"]==obj.stat().st_size
        assert t["accepted"] and t["safety"]=="ordinary-native"
        assert header.resolve() in {Path(i["path"]).resolve() for i in d["inputs"]}
        assert obj.read_bytes().startswith(b"\x7fELF")
        objects.append(obj)
    exe=out/"list.app";link=out/"link.json"
    step("internal-link",[*flags,*objects,"--linker=cxclinker","--link-facts",link,"-o",exe],0)
    proof=json.loads(link.read_text())["proof"]
    assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"]
    assert proof["runtimeEhMembers"]>0 and proof["runtimeRttiMembers"]>0
    assert proof["executableBytes"]==exe.stat().st_size and exe.read_bytes().startswith(b"\x7fELF")
    step("target",[exe],42)
    for label in ("narrowing","raw_pointer","mutable_element"):
        obj=out/(label+".obj");diag=out/(label+".diagnostic.json")
        step(label,[*flags,f"--diagnostic-facts={diag}","-c",fixture/(label+".cpp"),"-o",obj],1)
        assert not obj.exists()
        report=json.loads(diag.read_text())
        assert report["accepted"] is False and report["complete"]
        assert any(row["stage"]=="semantic" for row in report["diagnostics"]),report
    strict=out/"strict.obj";safety=out/"strict.safety.jsonl";diag=out/"strict.diagnostic.json"
    step("strict-refusal",[*flags,"--strict",f"--safety-report={safety}",f"--diagnostic-facts={diag}","-c",fixture/"main.cpp","-o",strict],1)
    assert not strict.exists()
    if safety.exists():
        records=[json.loads(line) for line in safety.read_text().splitlines() if line.strip()]
        assert records and not records[-1]["accepted"]
    if diag.exists(): assert not json.loads(diag.read_text())["accepted"]
    print(f"S40_SELECTED_NATIVE_INITIALIZER_LIST_PASS observations={len(observations)} installed={a.installed}")
if __name__=="__main__":main()
