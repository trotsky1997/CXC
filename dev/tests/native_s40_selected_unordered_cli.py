#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual shared selected unordered map/set, real hash work and owner rollback."""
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
    fixture=Path(__file__).resolve().parent/"fixtures/native_selected_unordered"
    out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
    selected=sdk/"sysroot/usr/lib/cxc/freestanding-memory/include"
    functional=sdk/"sysroot/usr/lib/cxc/freestanding-functional/include/cx"
    memory=selected/"memory"
    identity=repo/"dev/src/preprocess/source/file_identity.h"
    flags=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
           f"--sysroot={sdk/'sysroot'}","-O0","-ffreestanding","--sdk-component=freestanding-runtime",
           "-I",repo/"dev/src"]
    originals={
      "unordered_map":repo/"sdk/native-minimal/freestanding-memory/include/unordered_map",
      "unordered_set":repo/"sdk/native-minimal/freestanding-memory/include/unordered_set",
      "cx/unordered_map.hpp":repo/"sdk/runtime/include/cx/unordered_map.hpp",
      "cx/unordered_set.hpp":repo/"sdk/runtime/include/cx/unordered_set.hpp",
      "cx/unordered_table.hpp":repo/"sdk/runtime/include/cx/unordered_table.hpp",
      "cx/linked_container.hpp":repo/"sdk/runtime/include/cx/linked_container.hpp",
      "cx/native_functional.hpp":repo/"sdk/runtime/include/cx/native_functional.hpp"}
    if a.installed:
        required={selected/f for f in originals if f!="cx/native_functional.hpp"}
        required.add(functional/"native_functional.hpp")
    else:
        overlay=out/"overlay";(overlay/"cx").mkdir(parents=True)
        for target,path in originals.items():(overlay/target).symlink_to(path)
        # Actual immutable installed neighboring dependencies; paths
        # remain bound to this selected SDK, never an unrelated source.
        for name in ("functional_core.hpp","floating_hash_core.hpp","scalar_hash_core.hpp",
                     "text_hash_core.hpp","copyable_enum_callback.hpp","inline_object_slot.hpp","native_exception_base.hpp"):
            (overlay/"cx"/name).symlink_to(functional/name)
        required=set(originals.values())
        flags+=["-I",overlay]
    required.update((identity,memory))
    assert all(f.is_file() for f in required)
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
    obj=out/"unordered.obj";deps=out/"dependencies.json";typed=out/"typed.json"
    step("ordinary-compile",[*flags,f"--dependency-facts={deps}",f"--typed-facts={typed}","-c",fixture/"main.cpp","-o",obj],0)
    d=json.loads(deps.read_text());t=json.loads(typed.read_text())
    assert d["accepted"] and d["complete"] and d["objectBytes"]==obj.stat().st_size
    assert t["accepted"] and t["safety"]=="ordinary-native"
    paths={Path(i["path"]).resolve() for i in d["inputs"]}
    assert {f.resolve() for f in required}<=paths
    assert obj.read_bytes().startswith(b"\x7fELF")
    exe=out/"unordered.app";link=out/"link.json"
    step("internal-link",[*flags,obj,"--linker=cxclinker","--link-facts",link,"-o",exe],0)
    proof=json.loads(link.read_text())["proof"]
    assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"]
    assert proof["runtimeEhMembers"]>0 and proof["runtimeRttiMembers"]>0
    assert Path(proof["sdkMemoryArchive"])==sdk/"sysroot/usr/lib/cxc/freestanding-memory/libcxrt-memory.a"
    assert proof["sdkMemoryMembersDecoded"]==1 and proof["sdkMemoryMembersSelected"]==1
    assert proof["executableBytes"]==exe.stat().st_size and exe.read_bytes().startswith(b"\x7fELF")
    raw=step("target",[exe],42)
    report=(out/"target.stdout").read_text()
    work=re.fullmatch(r"UNORDERED_WORK hash=(\d+) equal=(\d+) collisions=(\d+) rehash_no_hash=(\d+) constructed=(\d+) destroyed=(\d+)\n",report)
    assert work,report
    hashes,equal,collisions,rehashes,created,destroyed=map(int,work.groups())
    assert hashes>=64 and equal>=224 and collisions==224 and rehashes==2 and created==destroyed==9
    (out/"unordered-work.json").write_text(json.dumps({"hashCalls":hashes,"equalityCalls":equal,"initialCollisionComparisons":collisions,"rehashesWithoutHashOrEquality":rehashes,"constructed":created,"destroyed":destroyed},indent=2))
    # Actual selected C allocator maps one owned block at a time. Match
    # successful physical map/unmap events by address and exact extent,
    # including every temporary owned by the exception runtime.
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
    assert released==mapped==111 and not live,(mapped,released,live)
    step("checked-lookup",[exe,"checked-lookup"],42)
    # Direct gate owns semantic/Strict controls; installed reruns only affected positive actions.
    if not a.installed:
        for label in ("foreign_allocator","const_map_key","const_set_key","unsupported_extract","unsupported_at"):
            obj=out/(label+".obj");diag=out/(label+".diagnostic.json")
            step(label,[*flags,f"--diagnostic-facts={diag}","-c",fixture/(label+".cpp"),"-o",obj],1)
            assert not obj.exists()
            report=json.loads(diag.read_text());assert not report["accepted"] and report["complete"]
            assert any(row["stage"]=="semantic" for row in report["diagnostics"]),report
            if label=="unsupported_at":
                assert any(row["stage"]=="semantic" and "not a modifiable lvalue" in row["message"]
                           and row["location"]["file"]==str(fixture/(label+".cpp"))
                           for row in report["diagnostics"]),report
        strict=out/"strict.obj";safety=out/"strict.safety.jsonl";diag=out/"strict.diagnostic.json"
        step("strict-refusal",[*flags,"--strict",f"--safety-report={safety}",f"--diagnostic-facts={diag}","-c",fixture/"strict_owner.cpp","-o",strict],1)
        assert not strict.exists()
        if safety.exists():
            records=[json.loads(line) for line in safety.read_text().splitlines() if line.strip()]
            assert records and not records[-1]["accepted"]
        if diag.exists():assert not json.loads(diag.read_text())["accepted"]
    print(f"S40_SELECTED_NATIVE_UNORDERED_PASS observations={len(observations)} installed={a.installed} mappings={mapped} releases={released}")
if __name__=="__main__":main()
