#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual selected finite tuple ownership, reference binding, ABI and typed unwind."""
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
    fixture=Path(__file__).resolve().parent/"fixtures/native_selected_tuple"
    selected=sdk/"sysroot/usr/lib/cxc/freestanding-headers/include"
    header=selected/"cx/native_tuple.hpp" if a.installed else repo/"sdk/runtime/include/cx/native_tuple.hpp"
    wrapper=selected/"tuple" if a.installed else repo/"sdk/native-minimal/freestanding-headers/include/tuple"
    utility=selected/"utility" if a.installed else repo/"sdk/native-minimal/freestanding-headers/include/utility"
    actual_map=sdk/"sysroot/usr/lib/cxc/freestanding-memory/include/cx/native_map.hpp"
    actual_string=sdk/"sysroot/usr/lib/cxc/freestanding-string/include/cx/native_char_string.hpp"
    assert all(f.is_file() for f in (header,wrapper,utility,actual_map,actual_string))
    out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
    flags=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
           f"--sysroot={sdk/'sysroot'}","-O0","-ffreestanding","--sdk-component=freestanding-runtime"]
    if not a.installed:
        overlay=out/"overlay";(overlay/"cx").mkdir(parents=True)
        (overlay/"tuple").symlink_to(wrapper)
        (overlay/"cx/native_tuple.hpp").symlink_to(header)
        (overlay/"utility").symlink_to(utility)
        flags+=["-I",overlay]
    env={**os.environ,"LC_ALL":"C","NO_COLOR":"1"}
    observations=[]
    def step(label,argv,expected):
        t=time.monotonic_ns();trace=out/(label+".trace")
        proc=subprocess.run([a.strace,"-f","-qq","-e","trace=execve,execveat,connect,mmap,munmap","-s","8192","-o",str(trace),*map(str,argv)],
                            cwd=out,env=env,capture_output=True,text=True,timeout=120)
        elapsed=time.monotonic_ns()-t
        (out/(label+".stdout")).write_text(proc.stdout);(out/(label+".stderr")).write_text(proc.stderr)
        raw=trace.read_text();executed=re.findall(r'execve\("([^"]+)"',raw)
        observations.append({"label":label,"argv":list(map(str,argv)),"rc":proc.returncode,"elapsedNs":elapsed,"executed":executed})
        (out/"observations.json").write_text(json.dumps(observations,indent=2))
        assert executed==[str(argv[0])] and "execveat(" not in raw and "connect(" not in raw
        assert proc.returncode==expected,(label,proc.returncode,proc.stderr)
        return raw
    objects=[]
    for label in ("provider","main"):
        obj=out/(label+".obj");dep=out/(label+".dependencies.json");typed=out/(label+".typed.json")
        step(label+"-compile",[*flags,f"--dependency-facts={dep}",f"--typed-facts={typed}","-c",fixture/(label+".cpp"),"-o",obj],0)
        d=json.loads(dep.read_text());t=json.loads(typed.read_text())
        assert d["accepted"] and d["complete"] and d["objectBytes"]==obj.stat().st_size
        assert t["accepted"] and t["safety"]=="ordinary-native"
        paths={Path(i["path"]).resolve() for i in d["inputs"]}
        assert {header.resolve(),wrapper.resolve(),utility.resolve()}<=paths
        if label=="main": assert {actual_map.resolve(),actual_string.resolve()}<=paths
        assert obj.read_bytes().startswith(b"\x7fELF")
        objects.append(obj)
    exe=out/"tuple.app";link=out/"link.json"
    step("internal-link",[*flags,*objects,"--linker=cxclinker","--link-facts",link,"-o",exe],0)
    proof=json.loads(link.read_text())["proof"]
    assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"]
    assert proof["executableBytes"]==exe.stat().st_size and exe.read_bytes().startswith(b"\x7fELF")
    assert proof["sdkMemoryMembersDecoded"]==proof["sdkMemoryMembersSelected"]==1
    raw=step("target",[exe],42)
    live={};mapped=0;released=0
    for line in raw.splitlines():
        m=re.search(r"\bmmap\(NULL, (\d+), PROT_READ\|PROT_WRITE, MAP_PRIVATE\|MAP_ANONYMOUS, -1, 0\)\s+= (0x[0-9a-f]+)",line)
        if m:
            extent,address=int(m[1]),m[2];assert address not in live
            live[address]=extent;mapped+=1
        u=re.search(r"\bmunmap\((0x[0-9a-f]+), (\d+)\)\s+= 0$",line)
        if u:
            address,extent=u[1],int(u[2]);assert live.pop(address,None)==extent;released+=1
    (out/"allocation-ownership.json").write_text(json.dumps({"mapped":mapped,"released":released,"remaining":live},indent=2))
    # The runtime allocates and releases the thrown object's own block.
    assert released==mapped==10 and not live,(mapped,released,live)
    if not a.installed:
        for label in ("too_many","bad_index","rvalue_tie","array_decay","wrong_extent","sequence_cap"):
            obj=out/(label+".obj");diag=out/(label+".diagnostic.json")
            step(label,[*flags,f"--diagnostic-facts={diag}","-c",fixture/(label+".cpp"),"-o",obj],1)
            assert not obj.exists()
            d=json.loads(diag.read_text());assert not d["accepted"] and d["complete"]
            assert any(row["stage"]=="semantic" for row in d["diagnostics"]),d
        strict=out/"strict.obj";safety=out/"strict.safety.jsonl";diag=out/"strict.diagnostic.json"
        step("strict-wrapper",[*flags,"--strict",f"--safety-report={safety}",f"--diagnostic-facts={diag}","-c",fixture/"strict_tuple.cpp","-o",strict],1)
        assert not strict.exists()
        if safety.exists():
            records=[json.loads(line) for line in safety.read_text().splitlines() if line.strip()]
            assert records and not records[-1]["accepted"]
        d=json.loads(diag.read_text());assert not d["accepted"]
        assert any(row["stage"]=="strict" for row in d["diagnostics"]),d
    print(f"S40_SELECTED_NATIVE_TUPLE_PASS observations={len(observations)} installed={a.installed}")
if __name__=="__main__":main()
