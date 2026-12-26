#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual selected raw allocator traits and typed allocation failure."""
import argparse
import json
import os
from pathlib import Path
import re
import subprocess
import time


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler", required=True, type=Path)
    p.add_argument("--directory", required=True, type=Path)
    p.add_argument("--allocation-object",type=Path,
                   help="exact retained actual allocation provider object")
    p.add_argument("--overlay",type=Path,
                   help="fresh Linux-internal directory for explicit project-owned header paths")
    p.add_argument("--strace", default="/usr/bin/strace")
    p.add_argument("--resume-after-target",action="store_true")
    p.add_argument("--installed",action="store_true",
                   help="actual public installed memory header/archive, no project overlay or retained object")
    a = p.parse_args()
    if a.installed:
        if a.allocation_object or a.overlay or a.resume_after_target:
            p.error("--installed uses only the actual installed SDK, no direct source replay")
    elif not a.allocation_object or not a.overlay:
        p.error("direct source proof requires --allocation-object and --overlay")
    driver = a.compiler.resolve(strict=True)
    sdk = driver.parent.parent
    out = a.directory.resolve()
    if a.resume_after_target:
        assert out.is_dir() and not (out/"observation.json").exists()
        assert not any((out/(label+".exit")).exists() for label in ("overaligned","strict-refusal"))
    else:
        out.mkdir(parents=True, exist_ok=False)
    fixture = Path(__file__).resolve().parent / "fixtures/native_selected_allocator"
    own=Path(__file__).resolve().parents[2]/"sdk/runtime/include/cx"
    base = [str(driver), "--backend=native", "--target=linux", "--compile-device=cpu",
            "-std=c++23", "--sysroot=" + str(sdk / "sysroot"), "-nostdinc", "-nostdinc++",
            "-ffreestanding", "--sdk-component=freestanding-runtime", "-O0"]
    provider=accepted=None
    if a.installed:
        selected=sdk/"sysroot/usr/lib/cxc"
        headers={(selected/name).resolve(strict=True) for name in (
            "freestanding-memory/include/memory",
            "freestanding-memory/include/cx/native_allocator.hpp",
            "freestanding-memory/include/cx/native_unique_ptr.hpp",
            "freestanding-string/include/cx/native_char_string.hpp",
            "freestanding-vector/include/cx/native_vector.hpp",
            "freestanding-functional/include/cx/native_exception_base.hpp")}
        project_dependencies={(fixture/"main.cpp").resolve(strict=True)}
    else:
        provider=a.allocation_object.resolve(strict=True)
        prior=json.loads((provider.parent/"observations.json").read_text())
        accepted=next(x for x in prior if x["label"]=="provider-compile")
        assert accepted["rc"]==0 and accepted["executed"]==[str(driver)]
        assert str(provider) in accepted["argv"]
        prior_dep=json.loads((provider.parent/"allocation.dependencies.json").read_text())
        assert prior_dep["accepted"] and prior_dep["objectBytes"]==provider.stat().st_size
        assert provider.read_bytes()[:6]==b"\x7fELF\x02\x01"
        overlay=a.overlay.resolve()
        if not a.resume_after_target:
            (overlay/"cx").mkdir(parents=True,exist_ok=False)
        names=("native_allocator.hpp","native_char_string.hpp","native_vector.hpp","native_exception_base.hpp")
        headers={(own/name).resolve(strict=True) for name in names}
        project_dependencies=headers
        for name in names:
            path=overlay/"cx"/name
            if a.resume_after_target:
                assert path.is_symlink() and path.resolve(strict=True)==(own/name).resolve(strict=True)
            else:
                path.symlink_to((own/name).resolve(strict=True))
        base.extend(["-I",str(overlay)])
    env = {**os.environ, "LC_ALL": "C", "NO_COLOR": "1", "PATH": str(driver.parent)}
    for key in ("CX_CXX", "CX_SCANNER", "GCC_EXEC_PREFIX", "COMPILER_PATH", "CPATH",
                "C_INCLUDE_PATH", "CPLUS_INCLUDE_PATH", "LIBRARY_PATH", "LD_LIBRARY_PATH"):
        env.pop(key, None)
    actions = {}
    started = time.monotonic_ns()

    def run(label, argv, expected, events="execve,execveat,connect"):
        trace = out / (label + ".trace")
        retained=a.resume_after_target and label in ("selected-ordinary","internal-link","actual-target")
        if retained:
            r=subprocess.CompletedProcess(argv,int((out/(label+".exit")).read_text()),
                (out/(label+".stdout")).read_bytes(),(out/(label+".stderr")).read_bytes())
            elapsed=None
        else:
            begin=time.monotonic_ns()
            r=subprocess.run([a.strace,"-f","-qq","-s","16384","-e","trace="+events,
                              "-o",str(trace),*map(os.fspath,argv)],
                             cwd=out,env=env,capture_output=True,timeout=120)
            elapsed=time.monotonic_ns()-begin
            (out/(label+".stdout")).write_bytes(r.stdout)
            (out/(label+".stderr")).write_bytes(r.stderr)
            (out/(label+".exit")).write_text(str(r.returncode))
        raw = trace.read_text()
        executed = re.findall(r'execve\("([^"]+)"', raw)
        actions[label] = {"rc": r.returncode, "elapsedNs": elapsed, "actualExecves": executed,"retained":retained}
        assert executed == [os.fspath(argv[0])] and "execveat(" not in raw and "connect(" not in raw
        assert r.returncode == expected, (label,r.stderr)
        return r,raw

    src,obj=fixture/("installed.cpp" if a.installed else "main.cpp"),out/"witness.obj"
    typed,deps=out/"typed.json",out/"deps.json"
    run("selected-ordinary",[*base,"--typed-facts="+str(typed),"--dependency-facts="+str(deps),"-c",src,"-o",obj],0)
    t,d=json.loads(typed.read_text()),json.loads(deps.read_text())
    assert t["accepted"] and t["safety"]=="ordinary-native"
    assert d["accepted"] and d["complete"] and d["cacheable"]
    assert {x["path"] for x in d["inputs"]} == set(t["dependencies"]) | {str(src)}
    physical={Path(x).resolve(strict=True) for x in t["dependencies"]}
    assert headers<=physical,t["dependencies"]
    assert all(x.is_relative_to(sdk/"sysroot") or x in project_dependencies for x in physical)
    assert project_dependencies<=physical
    assert {Path(x["path"]).resolve(strict=True) for x in d["inputs"]}==physical|{src.resolve(strict=True)}
    for name in ("freestanding-vector/include/vector","freestanding-string/include/string",
                 "freestanding-functional/include/cx/inline_object_slot.hpp"):
        assert (sdk/"sysroot/usr/lib/cxc"/name).resolve(strict=True) in physical
    assert obj.read_bytes()[:6]==b"\x7fELF\x02\x01" and d["objectBytes"]==obj.stat().st_size
    app,facts=out/"witness.app",out/"link.json"
    inputs=[obj] if a.installed else [obj,provider]
    run("internal-link",[*base,"--linker=cxclinker","--link-facts",facts,*inputs,"-o",app],0)
    proof=json.loads(facts.read_text())["proof"]
    assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"]
    assert proof["sdkCstdlibMembersDecoded"]==3 and proof["sdkCstdlibMembersSelected"]>=1
    assert proof["sdkFunctionalMembersDecoded"]>=1 and proof["sdkFunctionalMembersSelected"]>=1,proof
    if a.installed:
        assert proof["sdkMemoryMembersDecoded"]==proof["sdkMemoryMembersSelected"]==1,proof
        assert Path(proof["sdkMemoryArchive"]).resolve(strict=True)==(
            sdk/"sysroot/usr/lib/cxc/freestanding-memory/libcxrt-memory.a").resolve(strict=True)
    assert app.read_bytes()[:6]==b"\x7fELF\x02\x01" and proof["executableBytes"]==app.stat().st_size
    result,raw=run("actual-target",[app],42,"execve,execveat,connect,mmap,munmap")
    assert result.stdout==result.stderr==b""
    active={}
    maps=unmaps=0
    events=[]
    for line in raw.splitlines():
        m=re.search(r'\bmmap\(NULL, (\d+), .*MAP_ANONYMOUS.*\)\s+= (0x[0-9a-f]+)',line)
        if m:
            size,address=int(m[1]),m[2]
            assert address not in active
            active[address]=size
            maps+=1
            events.append(("map",address,size))
        m=re.search(r'\bmunmap\((0x[0-9a-f]+), (\d+)\)\s+= 0',line)
        if m:
            address,size=m[1],int(m[2])
            assert active.pop(address)==size
            unmaps+=1
            events.append(("unmap",address,size))
    # The actual selected provider uses one host.cpp mmap per owner block
    # (requested bytes + 39 for 16 alignment and 24-byte Block). The
    # retained fixture first allocates 2*16 bytes, frees it, allocates
    # one 16-byte object, then deliberately throws before releasing raw.
    # The exact linker-generated EH support requests one 1 MiB arena
    # on first small exception; small/medium releases recycle its
    # children and only large standalone blocks invoke munmap.
    runtime=own.parents[3]/"dev/src/native/link/runtime_support.cpp"
    source=runtime.read_text()
    assert "const int64_t kChunkBytes = 1048576;" in source
    assert "r.call(Kind::Ptr, mmap, { r.integer(kChunkBytes) })" in source
    assert 'fn("__cxa_allocate_exception", Kind::Ptr, { Kind::I64 }, true)' in source
    assert "Kind::Ptr, allocate(), { r.add(Kind::I64, r.param(0), r.integer(kExceptionHeader)) }" in source
    assert "r.call(Kind::Void, release(), { r.at(r.param(0), -kExceptionHeader) })" in source
    assert proof["runtimeSupportObjects"]==1 and proof["runtimeEhMembers"]>=1
    # Physical witness references actual EH and actual selected strong
    # allocation ABI. This read-only ELF inspection is not an execution
    # of the witness or a repeated compile.
    symbols=subprocess.run(["/usr/bin/readelf","-Ws",str(obj)],capture_output=True,text=True,check=True).stdout
    (out/"witness-symbols.txt").write_text(symbols)
    for symbol in ("__cxa_allocate_exception","__cxa_end_catch","cppgm_builtin_operator_new"):
        assert re.search(r"\bUND\s+"+symbol+r"\s*$",symbols,re.M),symbol
    assert len(events)>=5 and [x[0] for x in events[:5]]==["map","unmap","map","map","unmap"]
    assert [x[2] for x in events[:5]]==[71,71,55,1048576,55],events[:5]
    assert events[0][1]==events[1][1] and events[2][1]==events[4][1]
    arena=events[3][1]
    assert active=={arena:1048576} and maps==unmaps+1 and unmaps>0, (active,maps,unmaps)
    # Do not silently count a process-lifetime mapping as a released
    # owner allocation. Expose both raw counts and actual arena extent.
    arena_observation={"address":arena,"bytes":1048576,"mappings":1,"explicitUnmaps":0,
                       "scope":"native-eh-small-allocation-arena-process-lifetime",
                       "runtimeSource":str(runtime),"runtimeSupportObjects":proof["runtimeSupportObjects"],
                       "runtimeEhMembers":proof["runtimeEhMembers"]}
    overaligned=strict=None
    if not a.installed:
        negative=out/"overaligned.obj"
        diagnostic=out/"overaligned.diag.json"
        run("overaligned",[*base,"--diagnostic-facts="+str(diagnostic),"-c",fixture/"overaligned.cpp","-o",negative],1)
        assert not negative.exists()
        overaligned=json.loads(diagnostic.read_text())
        assert not overaligned["accepted"] and overaligned["complete"]
        assert any(x["stage"]=="semantic" and ("static assertion" in x["message"] or "alignment" in x["message"]) for x in overaligned["diagnostics"]),overaligned
        strict_obj,strict_diag=out/"strict.obj",out/"strict.diag.json"
        run("strict-refusal",[*base,"--strict","--safety-report="+str(out/"strict.safety.jsonl"),
                               "--diagnostic-facts="+str(strict_diag),"-c",src,"-o",strict_obj],1)
        strict=json.loads(strict_diag.read_text())
        assert not strict_obj.exists() and not strict["accepted"]
        assert any(x["stage"]=="strict" for x in strict["diagnostics"])
    observation={"scope":"native-installed-raw-allocator-traits" if a.installed else "native-selected-raw-allocator-traits",
                 "fullNativeStrictSelfBootstrapAccepted":False,
                 "targetValidatedChecks":14,"objectBytes":obj.stat().st_size,
                 "typedWork":t["work"],"dependencyWork":{k:d[k] for k in ("inputBytes","inputIdentities","probeAttempts")},
                 "executableBytes":app.stat().st_size,"link":proof,
                 "retainedProviderObject":str(provider) if provider else None,"retainedProviderBytes":provider.stat().st_size if provider else None,
                 "retainedProviderCompile":accepted,"projectHeaderPaths":sorted(str(x) for x in project_dependencies),
                 "selectedRequiredHeaders":sorted(str(x) for x in headers),
                 "actualAnonymousMappings":maps,"actualAnonymousUnmaps":unmaps,
                 "ownerMappings":maps-1,"ownerUnmaps":unmaps,"processLifetimeArena":arena_observation,"overaligned":overaligned,
                 "strictDiagnostics":strict,"actualActions":actions,"elapsedNs":time.monotonic_ns()-started}
    (out/"observation.json").write_text(json.dumps(observation,indent=2))
    print(json.dumps(observation))


if __name__=="__main__":
    main()
