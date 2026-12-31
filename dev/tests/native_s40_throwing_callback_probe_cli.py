#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual pre-change enum callback refusal and ordinary Course EH control."""
import argparse,json,os,re,subprocess,time
from pathlib import Path

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True)
    p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--strace",default="strace")
    a=p.parse_args()
    driver=a.compiler.resolve(strict=True); sdk=driver.parent.parent
    repo=Path(__file__).resolve().parents[2]
    include=repo/"sdk/runtime/include"
    src=Path(__file__).resolve().parent/"fixtures/native_copyable_enum_callback/throwing_control.cpp"
    out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
    obj=out/"control.obj"; exe=out/"control.app"; old=out/"old.obj"
    flags=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
           f"--sysroot={sdk/'sysroot'}","-O0","-I",include]
    env={**os.environ,"LC_ALL":"C","NO_COLOR":"1"}
    observations=[]
    def step(label,argv):
        trace=out/(label+".trace"); t=time.monotonic_ns()
        proc=subprocess.run([a.strace,"-f","-qq","-e","trace=execve,execveat,connect","-s","8192","-o",str(trace),
                             *map(str,argv)],cwd=out,env=env,capture_output=True,text=True,timeout=120)
        elapsed=time.monotonic_ns()-t
        (out/(label+".stdout")).write_text(proc.stdout)
        (out/(label+".stderr")).write_text(proc.stderr)
        raw=trace.read_text(); executes=re.findall(r'execve\("([^"]+)"',raw)
        assert executes==[str(argv[0])] and "execveat(" not in raw and "connect(" not in raw
        observations.append({"label":label,"argv":list(map(str,argv)),"rc":proc.returncode,"elapsedNs":elapsed,"executed":executes})
        (out/"observation.json").write_text(json.dumps(observations,indent=2))
        print(label,proc.returncode,elapsed,flush=True)
        return proc
    diag=out/"existing.diagnostic.json"
    reject=step("existing-callback-refusal",[*flags,"-DCX_EXISTING_CALLBACK=1",f"--diagnostic-facts={diag}","-c",src,"-o",old])
    assert reject.returncode!=0 and not old.exists(),reject.stderr
    report=json.loads(diag.read_text())
    assert report["accepted"] is False and any(row["stage"]=="semantic" and "static assertion failed" in row["message"] for row in report["diagnostics"]),report
    # Keep all actual first diagnostics on control failure; never execute
    # a failed artifact or silently switch to an alternate compiler/linker.
    typed=out/"control.typed.json"; deps=out/"control.deps.json"; d=out/"control.diagnostic.json"
    c=step("course-control-compile",[*flags,f"--typed-facts={typed}",f"--dependency-facts={deps}",f"--diagnostic-facts={d}","-c",src,"-o",obj])
    if c.returncode!=0: assert not obj.exists(); return 1
    assert obj.read_bytes().startswith(b"\x7fELF")
    facts=out/"control.link.json"
    l=step("course-control-link",[*flags,obj,"--linker=cxclinker","--link-facts",facts,"-o",exe])
    if l.returncode!=0: assert not exe.exists(); return 1
    proof=json.loads(facts.read_text())["proof"]
    assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"]
    r=step("course-control-target",[exe])
    if r.returncode!=42:return 1
    print("S40_THROWING_CALLBACK_CONTROL_PASS")
    return 0
if __name__=="__main__":raise SystemExit(main())
