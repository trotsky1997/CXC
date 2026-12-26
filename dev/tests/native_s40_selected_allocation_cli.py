#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Real Native selected allocation ABI provider and deterministic typed failures."""
import argparse,json,os,re,subprocess,time
from pathlib import Path

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True)
    p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--installed",action="store_true",help="use the verified selected allocation archive rather than explicit source provider")
    p.add_argument("--strace",default="strace")
    a=p.parse_args()
    driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
    repo=Path(__file__).resolve().parents[2]
    fixture=Path(__file__).resolve().parent/"fixtures/native_selected_allocation/main.cpp"
    out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
    flags=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
           f"--sysroot={sdk/'sysroot'}","-O0","-ffreestanding","--sdk-component=freestanding-runtime"]
    if not a.installed:flags+=["-DCX_ALLOCATION_SOURCE_PROBE=1"]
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
    if not a.installed:
        obj=out/"allocation.obj";deps=out/"allocation.dependencies.json";diag=out/"allocation.diagnostic.json"
        step("provider-compile",[*flags,f"--dependency-facts={deps}",f"--diagnostic-facts={diag}","-c",repo/"sdk/runtime/native_memory_allocation.cpp","-o",obj],0)
        d=json.loads(deps.read_text());assert d["accepted"] and d["complete"] and d["objectBytes"]==obj.stat().st_size
        assert obj.read_bytes().startswith(b"\x7fELF")
        objects.append(obj)
        # Actual physical local ELF inspection only, not a compiler/link fallback.
        elf=subprocess.run(["readelf","-W","-h","-S","-g","-s","-r",str(obj)],cwd=out,env=env,capture_output=True,text=True,timeout=15)
        (out/"allocation.elf.txt").write_text(elf.stdout);(out/"allocation.elf.stderr").write_text(elf.stderr)
        assert elf.returncode==0
        # The actual Course lowerer canonicalizes unsized replaceable
        # operators to cppgm_builtin_*; there must be exactly one body
        # per name. Sized overloads retain their actual ABI names.
        for symbol in ("_ZdlPvm","_ZdaPvm",
                       "cppgm_builtin_operator_new","cppgm_builtin_operator_new_array",
                       "cppgm_builtin_operator_delete","cppgm_builtin_operator_delete_array",
                       "__cxa_throw_bad_array_new_length"):
            assert re.search(r"GLOBAL\s+DEFAULT\s+\d+\s+"+re.escape(symbol)+r"$",elf.stdout,re.MULTILINE),symbol

    obj=out/"consumer.obj";deps=out/"consumer.dependencies.json";typed=out/"consumer.typed.json"
    step("consumer-compile",[*flags,f"--dependency-facts={deps}",f"--typed-facts={typed}","-c",fixture,"-o",obj],0)
    d=json.loads(deps.read_text());t=json.loads(typed.read_text())
    assert d["accepted"] and d["complete"] and d["objectBytes"]==obj.stat().st_size
    assert t["accepted"] and t["safety"]=="ordinary-native"
    assert obj.read_bytes().startswith(b"\x7fELF")
    objects.insert(0,obj)
    exe=out/"allocation.app";link=out/"link.json"
    step("internal-link",[*flags,*objects,"--linker=cxclinker","--link-facts",link,"-o",exe],0)
    proof=json.loads(link.read_text())["proof"]
    assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"]
    assert proof["runtimeEhMembers"]>0 and proof["runtimeRttiMembers"]>0
    if a.installed:
        assert Path(proof["sdkMemoryArchive"])==sdk/"sysroot/usr/lib/cxc/freestanding-memory/libcxrt-memory.a"
        assert proof["sdkMemoryMembersDecoded"]==1 and proof["sdkMemoryMembersSelected"]==1
    assert proof["executableBytes"]==exe.stat().st_size and exe.read_bytes().startswith(b"\x7fELF")
    step("target",[exe],42)
    strict=out/"strict.obj";safety=out/"strict.safety.jsonl";diag=out/"strict.diagnostic.json"
    step("strict-refusal",[*flags,"--strict",f"--safety-report={safety}",f"--diagnostic-facts={diag}","-c",fixture,"-o",strict],1)
    assert not strict.exists()
    if safety.exists():
        records=[json.loads(line) for line in safety.read_text().splitlines() if line.strip()]
        assert records and not records[-1]["accepted"]
    if diag.exists(): assert not json.loads(diag.read_text())["accepted"]
    print(f"S40_SELECTED_NATIVE_ALLOCATION_PASS observations={len(observations)} installed={a.installed}")
if __name__=="__main__":main()
