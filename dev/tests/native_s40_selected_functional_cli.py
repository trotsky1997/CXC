#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual physically selected finite functional component, Native ordinary."""
import argparse,json,os,re,subprocess,time
from pathlib import Path

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True)
    p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--strace",default="strace")
    a=p.parse_args()
    driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
    fixture=Path(__file__).resolve().parent/"fixtures/native_selected_functional"
    out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
    component=sdk/"sysroot/usr/lib/cxc/freestanding-functional"
    selected=component/"include"
    assert (selected/"functional").is_file() and (selected/"cx/native_functional.hpp").is_file()
    flags=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
           f"--sysroot={sdk/'sysroot'}","-O0","-ffreestanding","--sdk-component=freestanding-runtime"]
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
    src=fixture/"main.cpp";obj=out/"functional.obj";exe=out/"functional.app"
    deps=out/"dependencies.json";typed=out/"typed.json";link=out/"link.json"
    step("ordinary-compile",[*flags,f"--dependency-facts={deps}",f"--typed-facts={typed}","-c",src,"-o",obj],0)
    d=json.loads(deps.read_text());t=json.loads(typed.read_text())
    assert d["accepted"] and d["complete"] and d["objectBytes"]==obj.stat().st_size and t["accepted"] and t["safety"]=="ordinary-native"
    paths={Path(i["path"]).resolve() for i in d["inputs"]}
    assert {selected/"functional",selected/"cx/native_functional.hpp",selected/"cx/native_exception_base.hpp"} <= paths
    assert sdk/"sysroot/usr/lib/cxc/freestanding-string/include/string" in paths
    assert obj.read_bytes().startswith(b"\x7fELF")
    step("internal-link",[*flags,obj,"--linker=cxclinker","--link-facts",link,"-o",exe],0)
    proof=json.loads(link.read_text())["proof"]
    assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"]
    assert proof["runtimeEhMembers"]>0 and proof["runtimeRttiMembers"]>0
    assert Path(proof["sdkFunctionalArchive"]).parent==component
    assert proof["sdkFunctionalMembersDecoded"]>=1 and proof["sdkFunctionalMembersSelected"]>=1
    assert proof["executableBytes"]==exe.stat().st_size and exe.read_bytes().startswith(b"\x7fELF")
    step("target",[exe],42)
    for label in ("unsupported_signature","unsupported_event","unsupported_capacity","unsupported_copy",
                  "unsupported_pointer_order","unsupported_hash"):
        obj=out/(label+".obj");diag=out/(label+".diagnostic.json")
        step(label,[*flags,f"--diagnostic-facts={diag}","-c",fixture/(label+".cpp"),"-o",obj],1)
        assert not obj.exists()
        report=json.loads(diag.read_text());assert report["accepted"] is False and report["complete"]
        assert any(row["stage"]=="semantic" for row in report["diagnostics"]),report
    strict=out/"strict.obj";safety=out/"strict.safety.jsonl";diag=out/"strict.diagnostic.json"
    step("strict-refusal",[*flags,"--strict",f"--safety-report={safety}",f"--diagnostic-facts={diag}","-c",src,"-o",strict],1)
    assert not strict.exists()
    if safety.exists():
        records=[json.loads(line) for line in safety.read_text().splitlines() if line.strip()]
        assert records and not records[-1]["accepted"]
    if diag.exists(): assert not json.loads(diag.read_text())["accepted"]
    print(f"S40_SELECTED_NATIVE_FUNCTIONAL_PASS observations={len(observations)}")
if __name__=="__main__":main()
