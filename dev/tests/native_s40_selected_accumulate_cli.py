#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual selected ordered fold with Native source/physical provenance."""
import argparse,json,os,re,subprocess,time
from pathlib import Path

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True);p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--installed",action="store_true");p.add_argument("--strace",default="strace")
    a=p.parse_args();driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
    repo=Path(__file__).resolve().parents[2];fixture=Path(__file__).resolve().parent/"fixtures/native_selected_accumulate"
    out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
    selected=sdk/"sysroot/usr/lib/cxc/freestanding-headers/include"
    originals={"numeric":repo/"sdk/native-minimal/freestanding-headers/include/numeric","cx/native_accumulate.hpp":repo/"sdk/runtime/include/cx/native_accumulate.hpp"}
    flags=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",f"--sysroot={sdk/'sysroot'}","-O0","-ffreestanding","--sdk-component=freestanding-runtime"]
    if a.installed: required={selected/f for f in originals}
    else:
        overlay=out/"overlay";(overlay/"cx").mkdir(parents=True)
        for target,path in originals.items():(overlay/target).symlink_to(path)
        required=set(originals.values());flags+=["-I",overlay]
    assert all(f.is_file() for f in required)
    observations=[];env={**os.environ,"LC_ALL":"C","NO_COLOR":"1"}
    def step(label,argv,expected):
        start=time.monotonic_ns();trace=out/(label+".trace")
        r=subprocess.run([a.strace,"-f","-qq","-e","trace=execve,execveat,connect,mmap,munmap,write","-s","8192","-o",str(trace),*map(str,argv)],cwd=out,env=env,capture_output=True,timeout=180)
        elapsed=time.monotonic_ns()-start
        (out/(label+".stdout")).write_bytes(r.stdout);(out/(label+".stderr")).write_bytes(r.stderr)
        raw=trace.read_text();executed=re.findall(r'execve\("([^"]+)"',raw)
        observations.append({"label":label,"argv":list(map(str,argv)),"rc":r.returncode,"elapsedNs":elapsed,"executed":executed})
        (out/"observations.json").write_text(json.dumps(observations,indent=2))
        assert executed==[str(argv[0])] and "execveat(" not in raw and "connect(" not in raw
        assert r.returncode==expected,(label,r.returncode,r.stderr)
        return r,raw
    obj=out/"accumulate.obj";deps=out/"dependencies.json";typed=out/"typed.json"
    step("ordinary-compile",[*flags,f"--dependency-facts={deps}",f"--typed-facts={typed}","-c",fixture/"main.cpp","-o",obj],0)
    d=json.loads(deps.read_text());t=json.loads(typed.read_text());paths={Path(i["path"]).resolve() for i in d["inputs"]}
    assert d["accepted"] and d["complete"] and d["objectBytes"]==obj.stat().st_size
    assert t["accepted"] and t["safety"]=="ordinary-native" and {f.resolve() for f in required}<=paths
    assert obj.read_bytes().startswith(b"\x7fELF")
    exe=out/"accumulate.app";link=out/"link.json"
    step("internal-link",[*flags,obj,"--linker=cxclinker","--link-facts",link,"-o",exe],0)
    proof=json.loads(link.read_text())["proof"];assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"]
    assert proof["sdkOutputMembersSelected"]==proof["sdkMemoryMembersSelected"]==1 and proof["runtimeEhMembers"]>0
    assert proof["executableBytes"]==exe.stat().st_size and exe.read_bytes().startswith(b"\x7fELF")
    target,trace=step("target",[exe],42)
    assert target.stdout==b"fold:1234 calls:4 reverse:/leaf/root index:4 fields:2 stop:3\n" and target.stderr==b""
    live={};mapped=released=0
    for line in trace.splitlines():
        m=re.search(r"\bmmap\(NULL, (\d+), PROT_READ\|PROT_WRITE, MAP_PRIVATE\|MAP_ANONYMOUS, -1, 0\)\s+= (0x[0-9a-f]+)",line)
        if m:
            size,address=int(m[1]),m[2];assert address not in live;live[address]=size;mapped+=1
        u=re.search(r"\bmunmap\((0x[0-9a-f]+), (\d+)\)\s+= 0$",line)
        if u:
            address,size=u[1],int(u[2]);assert live.pop(address,None)==size;released+=1
    (out/"allocation-ownership.json").write_text(json.dumps({"mapped":mapped,"released":released,"remaining":live},indent=2))
    assert mapped==released+1 and released>0 and list(live.values())==[1048576]
    if not a.installed:
        for label,extra in (("unsupported_reduce",[]),("strict",["--strict",f"--safety-report={out/'strict.safety.jsonl'}"])):
            obj=out/(label+".obj");diag=out/(label+".diagnostic.json")
            step(label,[*flags,*extra,f"--diagnostic-facts={diag}","-c",fixture/(label+".cpp"),"-o",obj],1)
            assert not obj.exists()
            report=json.loads(diag.read_text());assert not report["accepted"]
            assert any(x["stage"]==("strict" if label=="strict" else "semantic") for x in report["diagnostics"]),report
    print(f"S40_SELECTED_NATIVE_ACCUMULATE_PASS observations={len(observations)} installed={a.installed} mappings={mapped} releases={released}")
if __name__=="__main__":main()
