#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual new functional source + selected string + exception leaf before packaging."""
import argparse,json,os,re,subprocess,time
from pathlib import Path

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True)
    p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--strace",default="strace")
    a=p.parse_args()
    driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
    repo=Path(__file__).resolve().parents[2]
    src=Path(__file__).resolve().parent/"fixtures/native_selected_functional/main.cpp"
    out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
    flags=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
           f"--sysroot={sdk/'sysroot'}","-O0","-ffreestanding","--sdk-component=freestanding-runtime"]
    env={**os.environ,"LC_ALL":"C","NO_COLOR":"1"}
    observations=[]
    def step(label,argv):
        t=time.monotonic_ns();trace=out/(label+".trace")
        proc=subprocess.run([a.strace,"-f","-qq","-e","trace=execve,execveat,connect","-s","8192","-o",str(trace),*map(str,argv)],
                            cwd=out,env=env,capture_output=True,text=True,timeout=120)
        elapsed=time.monotonic_ns()-t
        (out/(label+".stdout")).write_text(proc.stdout);(out/(label+".stderr")).write_text(proc.stderr)
        raw=trace.read_text();executed=re.findall(r'execve\("([^"]+)"',raw)
        observations.append({"label":label,"argv":list(map(str,argv)),"rc":proc.returncode,"elapsedNs":elapsed,"executed":executed})
        (out/"observations.json").write_text(json.dumps(observations,indent=2))
        assert executed==[str(argv[0])] and "execveat(" not in raw and "connect(" not in raw
        print(label,proc.returncode,elapsed,flush=True)
        return proc
    leaf=out/"exception_base.obj"; ld=out/"exception.dependencies.json"; diag=out/"exception.diagnostic.json"
    result=step("exception-compile",[*flags,"-DCX_NATIVE_SELECTED_FUNCTIONAL=1",f"--dependency-facts={ld}",f"--diagnostic-facts={diag}",
                 "-c",repo/"sdk/runtime/exception_base.cpp","-o",leaf])
    if result.returncode!=0: assert not leaf.exists();return 1
    assert leaf.read_bytes().startswith(b"\x7fELF")
    # Physical ELF input inventory, before selecting it in an SDK archive.
    # GNU readelf only reads the actual locally generated object; it is
    # not a compiler or linker fallback.
    readelf=subprocess.run(["readelf","-W","-h","-S","-s","-r",str(leaf)],cwd=out,env=env,capture_output=True,text=True,timeout=15)
    (out/"exception.elf.txt").write_text(readelf.stdout)
    (out/"exception.elf.stderr").write_text(readelf.stderr)
    assert readelf.returncode==0
    obj=out/"functional.obj"; deps=out/"functional.dependencies.json"; typed=out/"functional.typed.json"; diag=out/"functional.diagnostic.json"
    result=step("actual-functional-source-compile",[*flags,"-DCX_FUNCTIONAL_SOURCE_PROBE=1",f"--dependency-facts={deps}",
                 f"--typed-facts={typed}",f"--diagnostic-facts={diag}","-c",src,"-o",obj])
    if result.returncode!=0: assert not obj.exists();return 1
    d=json.loads(deps.read_text());t=json.loads(typed.read_text())
    assert d["accepted"] and d["complete"] and t["accepted"] and t["safety"]=="ordinary-native"
    paths={Path(i["path"]).resolve() for i in d["inputs"]}
    assert repo/"sdk/runtime/include/cx/native_functional.hpp" in paths
    assert sdk/"sysroot/usr/lib/cxc/freestanding-string/include/string" in paths
    assert sdk/"sysroot/usr/lib/cxc/freestanding-string/include/cx/native_char_string.hpp" in paths
    exe=out/"functional.app"; link=out/"functional.link.json"
    result=step("actual-functional-source-link",[*flags,obj,leaf,"--linker=cxclinker","--link-facts",link,"-o",exe])
    if result.returncode!=0: assert not exe.exists();return 1
    proof=json.loads(link.read_text())["proof"]
    assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"]
    assert proof["runtimeEhMembers"]>0 and proof["runtimeRttiMembers"]>0
    result=step("actual-functional-source-run",[exe])
    if result.returncode!=42:return 1
    print("S40_FUNCTIONAL_SOURCE_PROBE_PASS")
    return 0
if __name__=="__main__":raise SystemExit(main())
