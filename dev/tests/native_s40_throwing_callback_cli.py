#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual ordinary Native finite throwing enum callback and narrow controls."""
import argparse,json,os,re,subprocess,time
from pathlib import Path

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True)
    p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--strace",default="strace")
    a=p.parse_args()
    driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
    repo=Path(__file__).resolve().parents[2];include=repo/"sdk/runtime/include"
    fixture=Path(__file__).resolve().parent/"fixtures/native_copyable_enum_callback"
    out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
    flags=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
           f"--sysroot={sdk/'sysroot'}","-O0","-I",include]
    env={**os.environ,"LC_ALL":"C","NO_COLOR":"1"}
    observations=[]
    def step(name,argv,expected):
        trace=out/(name+".trace");t=time.monotonic_ns()
        proc=subprocess.run([a.strace,"-f","-qq","-e","trace=execve,execveat,connect","-s","8192","-o",str(trace),
                             *map(str,argv)],cwd=out,env=env,capture_output=True,text=True,timeout=120)
        elapsed=time.monotonic_ns()-t
        (out/(name+".stdout")).write_text(proc.stdout); (out/(name+".stderr")).write_text(proc.stderr)
        raw=trace.read_text(); executed=re.findall(r'execve\("([^"]+)"',raw)
        observations.append({"name":name,"argv":list(map(str,argv)),"rc":proc.returncode,"elapsedNs":elapsed,"executed":executed})
        (out/"observations.json").write_text(json.dumps(observations,indent=2))
        assert executed==[str(argv[0])] and "execveat(" not in raw and "connect(" not in raw
        assert proc.returncode==expected,(name,proc.returncode,proc.stderr)
        return proc
    def ordinary(label,src):
        obj=out/(label+".obj"); exe=out/(label+".app")
        deps=out/(label+".deps.json"); typed=out/(label+".typed.json")
        step(label+"-compile",[*flags,f"--typed-facts={typed}",f"--dependency-facts={deps}","-c",src,"-o",obj],0)
        t=json.loads(typed.read_text());d=json.loads(deps.read_text())
        assert t["accepted"] and t["safety"]=="ordinary-native"
        assert {str(include/"cx/copyable_enum_callback.hpp"),str(include/"cx/inline_object_slot.hpp")} <= {x["path"] for x in d["inputs"]}
        assert d["accepted"] and d["complete"] and d["objectBytes"]==obj.stat().st_size
        assert { "call_target","copy_target","move_target","destroy_target" } <= {row["name"] for row in t["entities"] if row.get("defined")}
        assert obj.read_bytes().startswith(b"\x7fELF")
        link=out/(label+".link.json")
        step(label+"-link",[*flags,obj,"--linker=cxclinker","--link-facts",link,"-o",exe],0)
        p=json.loads(link.read_text())["proof"]
        assert p["accepted"] and p["validatedInputs"] and p["validatedImage"]
        assert p["executableBytes"]==exe.stat().st_size and exe.read_bytes().startswith(b"\x7fELF")
        if label=="throwing-owner": assert p["runtimeEhMembers"]>0 and p["runtimeRttiMembers"]>0
        step(label+"-run",[exe],42)
    ordinary("throwing-owner",fixture/"throwing_owner.cpp")
    # One affected default regression, not another unrelated suite.
    ordinary("default-owner",fixture/"main.cpp")
    old=out/"old.obj"; diag=out/"default-throwing.diagnostic.json"
    step("default-throwing-refusal",[*flags,"-DCX_EXISTING_CALLBACK=1",f"--diagnostic-facts={diag}","-c",fixture/"throwing_control.cpp","-o",old],1)
    assert not old.exists()
    d=json.loads(diag.read_text())
    assert not d["accepted"] and any(row["stage"]=="semantic" and "static assertion failed" in row["message"] for row in d["diagnostics"])
    strict=out/"strict.obj"; safety=out/"strict.safety.jsonl"; diag=out/"strict.diagnostic.json"
    step("strict-refusal",[*flags,"--strict",f"--safety-report={safety}",f"--diagnostic-facts={diag}","-c",fixture/"throwing_owner.cpp","-o",strict],1)
    assert not strict.exists()
    d=json.loads(diag.read_text());s=[json.loads(line) for line in safety.read_text().splitlines() if line.strip()]
    assert not d["accepted"] and any(row["stage"]=="strict" for row in d["diagnostics"])
    assert not s[-1]["accepted"] and not s[-1]["validatedObject"]
    print(f"S40_THROWING_ENUM_CALLBACK_PASS observations={len(observations)}")
if __name__=="__main__":main()
