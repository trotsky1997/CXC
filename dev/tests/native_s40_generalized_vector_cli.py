#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual constrained vector owner with real production nested types."""
import argparse
import json
import os
from pathlib import Path
import re
import subprocess
import time


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",required=True,type=Path)
    p.add_argument("--directory",required=True,type=Path)
    p.add_argument("--overlay",type=Path)
    p.add_argument("--stdexcept-object",type=Path)
    p.add_argument("--stdexcept-receipt",type=Path)
    p.add_argument("--strace",default="/usr/bin/strace")
    p.add_argument("--installed",action="store_true",
                   help="actual installed selected vector/stdexcept; positive acceptance only")
    a=p.parse_args()
    if a.installed:
        if a.overlay or a.stdexcept_object or a.stdexcept_receipt:
            p.error("--installed requires actual installed headers/archive, no explicit provider or overlay")
    elif not a.overlay or not a.stdexcept_object or not a.stdexcept_receipt:
        p.error("direct source evidence requires the prior provider and explicit overlay")
    driver=a.compiler.resolve(strict=True)
    sdk=driver.parent.parent
    root=Path(__file__).resolve().parents[2]
    own=root/"sdk/runtime/include/cx"
    fixture=root/"dev/tests/fixtures/native_generalized_vector"
    out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
    project={(root/"dev/cxc_interpret_input_plan_types.h").resolve(strict=True),
             (root/"dev/src/driver/native_module_bmi.h").resolve(strict=True)}
    base=[str(driver),"--backend=native","--target=linux","--compile-device=cpu",
          "-std=c++23","--sysroot="+str(sdk/"sysroot"),"-nostdinc","-nostdinc++",
          "-ffreestanding","--sdk-component=freestanding-runtime","-O0"]
    provider=accepted=None
    if a.installed:
        selected=sdk/"sysroot/usr/lib/cxc"
        required={(selected/n).resolve(strict=True) for n in (
            "freestanding-vector/include/cx/native_vector.hpp",
            "freestanding-string/include/cx/native_char_string.hpp",
            "freestanding-stdexcept/include/stdexcept",
            "freestanding-stdexcept/include/cx/native_stdexcept.hpp",
            "freestanding-stdexcept/include/cx/native_stdexcept_abi.hpp")}
        must=required|project
        allowed=project
    else:
        overlay=a.overlay.resolve();(overlay/"cx").mkdir(parents=True,exist_ok=False)
        provider=a.stdexcept_object.resolve(strict=True)
        prior=json.loads(a.stdexcept_receipt.resolve(strict=True).read_text())
        accepted=prior["provider"]
        assert accepted["rc"]==0 and accepted["argv"][0]==str(driver)
        assert accepted["objectBytes"]==provider.stat().st_size
        assert str(provider) in accepted["argv"]
        assert str((root/"sdk/runtime/native_stdexcept.cpp").resolve(strict=True)) in accepted["argv"]
        assert prior["typed-target"]["rc"]==42 and prior["actual-stdexcept-link"]["rc"]==0
        assert prior["actual-stdexcept-link"]["proof"]["accepted"]
        assert provider.read_bytes()[:6]==b"\x7fELF\x02\x01"
        symbols=(provider.parent/"provider-symbols.stdout").read_text()
        assert "std::length_error" in symbols
        assert ">::basic_string(std::basic_string<char" not in symbols
        names=("native_vector.hpp","native_char_string.hpp","native_stdexcept.hpp","native_shared_count.hpp")
        required={(own/n).resolve(strict=True) for n in names}
        for name in names:
            (overlay/"cx"/name).symlink_to((own/name).resolve(strict=True))
        wrapper=(root/"sdk/native-minimal/freestanding-stdexcept/include/stdexcept").resolve(strict=True)
        (overlay/"stdexcept").symlink_to(wrapper)
        required.add(wrapper)
        allowed=required|project
        must=allowed-{(own/"native_shared_count.hpp").resolve(strict=True)}
        base.extend(["-I",str(overlay)])
    env={**os.environ,"LC_ALL":"C","NO_COLOR":"1","PATH":str(driver.parent)}
    for key in ("CX_CXX","CX_SCANNER","GCC_EXEC_PREFIX","COMPILER_PATH","CPATH",
                "C_INCLUDE_PATH","CPLUS_INCLUDE_PATH","LIBRARY_PATH","LD_LIBRARY_PATH"):
        env.pop(key,None)
    actions={}
    started=time.monotonic_ns()

    def run(label,argv,expected,events="execve,execveat,connect"):
        trace=out/(label+".trace")
        before=time.monotonic_ns()
        r=subprocess.run([a.strace,"-f","-qq","-s","16384","-e","trace="+events,
                          "-o",str(trace),*map(os.fspath,argv)],cwd=out,env=env,capture_output=True,timeout=120)
        elapsed=time.monotonic_ns()-before
        (out/(label+".stdout")).write_bytes(r.stdout)
        (out/(label+".stderr")).write_bytes(r.stderr)
        (out/(label+".exit")).write_text(str(r.returncode))
        raw=trace.read_text()
        executed=re.findall(r'execve\("([^"]+)"',raw)
        actions[label]={"rc":r.returncode,"elapsedNs":elapsed,"actualExecves":executed}
        assert executed==[os.fspath(argv[0])] and "execveat(" not in raw and "connect(" not in raw
        assert r.returncode==expected,(label,r.stderr)
        return r,raw

    src,obj=fixture/"main.cpp",out/"witness.obj"
    typed,deps=out/"typed.json",out/"deps.json"
    run("ordinary",[*base,"--typed-facts="+str(typed),"--dependency-facts="+str(deps),"-c",src,"-o",obj],0)
    t,d=json.loads(typed.read_text()),json.loads(deps.read_text())
    assert t["accepted"] and t["safety"]=="ordinary-native"
    assert d["accepted"] and d["complete"] and d["cacheable"] and d["objectBytes"]==obj.stat().st_size
    assert {x["path"] for x in d["inputs"]}==set(t["dependencies"])|{str(src)}
    physical={Path(x).resolve(strict=True) for x in t["dependencies"]}
    assert must<=physical and all(x in allowed or x.is_relative_to(sdk/"sysroot") for x in physical)
    assert {Path(x["path"]).resolve(strict=True) for x in d["inputs"]}==physical|{src.resolve(strict=True)}
    assert obj.read_bytes()[:6]==b"\x7fELF\x02\x01"
    app,facts=out/"witness.app",out/"link.json"
    inputs=[obj] if a.installed else [obj,provider]
    run("internal-link",[*base,"--linker=cxclinker","--link-facts",facts,*inputs,"-o",app],0)
    proof=json.loads(facts.read_text())["proof"]
    assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"]
    assert proof["sdkMemoryMembersDecoded"]==proof["sdkMemoryMembersSelected"]==1
    if a.installed:
        assert proof["sdkStdexceptMembersDecoded"]==proof["sdkStdexceptMembersSelected"]==1,proof
        assert Path(proof["sdkStdexceptArchive"]).resolve(strict=True)==(
            sdk/"sysroot/usr/lib/cxc/freestanding-stdexcept/libcxrt-stdexcept.a").resolve(strict=True)
    assert app.read_bytes()[:6]==b"\x7fELF\x02\x01" and proof["executableBytes"]==app.stat().st_size
    result,raw=run("target",[app],42,"execve,execveat,connect,mmap,munmap")
    assert result.stdout==result.stderr==b""
    active={}
    maps=unmaps=0
    for line in raw.splitlines():
        m=re.search(r'\bmmap\(NULL, (\d+), .*MAP_ANONYMOUS.*\)\s+= (0x[0-9a-f]+)',line)
        if m:
            size,address=int(m[1]),m[2]
            assert address not in active
            active[address]=size;maps+=1
        m=re.search(r'\bmunmap\((0x[0-9a-f]+), (\d+)\)\s+= 0',line)
        if m:
            address,size=m[1],int(m[2])
            assert active.pop(address)==size;unmaps+=1
    # Same genuine small-exception arena as previously independently
    # proved, with only bounded small fixture allocations and explicit
    # typed length rejection before any impossible byte request.
    runtime=(root/"dev/src/native/link/runtime_support.cpp").read_text()
    assert "const int64_t kChunkBytes = 1048576;" in runtime
    assert "r.call(Kind::Ptr, mmap, { r.integer(kChunkBytes) })" in runtime
    assert proof["runtimeSupportObjects"]==1 and proof["runtimeEhMembers"]>=1
    symbols=subprocess.run(["/usr/bin/readelf","-Ws",str(obj)],capture_output=True,text=True,check=True).stdout
    (out/"witness-symbols.txt").write_text(symbols)
    assert re.search(r"\bUND\s+__cxa_allocate_exception\s*$",symbols,re.M)
    assert len(active)==1 and list(active.values())==[1048576] and maps==unmaps+1,(active,maps,unmaps)
    invalid=strict=None
    if not a.installed:
        invalid={}
        for name in ("bool","overaligned","throwing_move"):
            bad,diag=out/(name+".obj"),out/(name+".diag.json")
            run(name,[*base,"--diagnostic-facts="+str(diag),"-c",fixture/(name+".cpp"),"-o",bad],1)
            data=json.loads(diag.read_text())
            assert not bad.exists() and not data["accepted"] and data["complete"]
            assert any(x["stage"]=="semantic" for x in data["diagnostics"])
            invalid[name]=data
        bad,diag=out/"strict.obj",out/"strict.diag.json"
        run("strict-refusal",[*base,"--strict","--safety-report="+str(out/"strict.safety.jsonl"),
                             "--diagnostic-facts="+str(diag),"-c",src,"-o",bad],1)
        strict=json.loads(diag.read_text())
        assert not bad.exists() and not strict["accepted"] and any(x["stage"]=="strict" for x in strict["diagnostics"])
    observation={"scope":"native-installed-constrained-vector-owner" if a.installed else "native-constrained-vector-owner-source",
                 "fullNativeStrictSelfBootstrapAccepted":False,"targetValidatedChecks":18,
                 "typedWork":t["work"],"dependencyWork":{k:d[k] for k in ("inputBytes","inputIdentities","probeAttempts")},
                 "objectBytes":obj.stat().st_size,"executableBytes":app.stat().st_size,"link":proof,
                 "actualAnonymousMappings":maps,"actualAnonymousUnmaps":unmaps,
                 "ownerMappings":maps-1,"ownerUnmaps":unmaps,"processLifetimeEhArenaBytes":1048576,
                 "retainedStdexceptObject":str(provider) if provider else None,"retainedStdexceptBytes":provider.stat().st_size if provider else None,"retainedStdexceptCompile":accepted,
                 "actualProjectHeaders":sorted(str(x) for x in physical&allowed),
                 "actualRequiredHeaders":sorted(str(x) for x in physical&required),
                 "unsupported":invalid,"strictDiagnostics":strict,"actualActions":actions,"elapsedNs":time.monotonic_ns()-started}
    (out/"observation.json").write_text(json.dumps(observation,indent=2))
    print(json.dumps(observation))


if __name__=="__main__":
    main()
