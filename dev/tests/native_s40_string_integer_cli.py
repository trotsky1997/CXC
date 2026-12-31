#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual six integer to_string overloads and original LowIR output path."""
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
    p.add_argument("--installed",action="store_true",help="Validate the matching installed headers only; retain prior direct negatives")
    p.add_argument("--strace",default="/usr/bin/strace")
    a=p.parse_args()
    if a.installed == (a.overlay is not None):
        p.error("choose exactly one of --installed or --overlay")
    driver=a.compiler.resolve(strict=True)
    sdk=driver.parent.parent
    root=Path(__file__).resolve().parents[2]
    fixture=root/"dev/tests/fixtures/native_string_integer"
    out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
    if a.installed:
        selected=sdk/"sysroot/usr/lib/cxc/freestanding-string/include/cx"
        actual={ (selected/name).resolve(strict=True) for name in
                ("native_char_string.hpp","native_decimal_tail.hpp") }
        assert all(x.is_relative_to(sdk/"sysroot") for x in actual)
        includes=[]
    else:
        overlay=a.overlay.resolve();(overlay/"cx").mkdir(parents=True,exist_ok=False)
        names=("native_char_string.hpp","native_char_traits.hpp","native_decimal_tail.hpp",
               "decimal_representation.hpp","decimal_digits_core.hpp")
        actual=set()
        for name in names:
            path=(root/"sdk/runtime/include/cx"/name).resolve(strict=True)
            (overlay/"cx"/name).symlink_to(path)
            actual.add(path)
        includes=["-I",str(overlay)]
    path_helper=(root/"dev/cxc_interpret_input_path.h").resolve(strict=True)
    required=actual|{path_helper}
    base=[str(driver),"--backend=native","--target=linux","--compile-device=cpu",
          "-std=c++23","--sysroot="+str(sdk/"sysroot"),"-nostdinc","-nostdinc++",
          "-ffreestanding","--sdk-component=freestanding-runtime",*includes,"-O0"]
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
    assert required<=physical and all(x in required or x.is_relative_to(sdk/"sysroot") for x in physical)
    assert {Path(x["path"]).resolve(strict=True) for x in d["inputs"]}==physical|{src.resolve(strict=True)}
    assert obj.read_bytes()[:6]==b"\x7fELF\x02\x01"
    app,facts=out/"witness.app",out/"link.json"
    run("internal-link",[*base,"--linker=cxclinker","--link-facts",facts,obj,"-o",app],0)
    proof=json.loads(facts.read_text())["proof"]
    assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"]
    inspect=[driver,"sdk","inspect","--root",sdk,"--target","linux-x64","--json",
             "--component","freestanding-runtime"]
    selected=json.loads(run("inspect-runtime",inspect,0)[0].stdout)
    count=selected["components"]["freestanding-cstdlib"]["archiveMembers"]
    assert proof["sdkCstdlibMembersDecoded"]==count==selected["work"]["cstdlibArchiveMembers"]
    assert 0<proof["sdkCstdlibMembersSelected"]<=count
    assert app.read_bytes()[:6]==b"\x7fELF\x02\x01" and proof["executableBytes"]==app.stat().st_size
    result,raw=run("target",[app],42,"execve,execveat,connect,mmap,munmap")
    assert result.stdout==result.stderr==b""
    active={};maps=unmaps=0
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
    assert not active and maps==unmaps and maps>0,(active,maps,unmaps)
    invalid=strict=None
    if not a.installed:
        bad,diag=out/"unsupported.obj",out/"unsupported.diag.json"
        run("unsupported",[*base,"--diagnostic-facts="+str(diag),"-c",fixture/"unsupported.cpp","-o",bad],1)
        invalid=json.loads(diag.read_text())
        assert not bad.exists() and not invalid["accepted"] and invalid["complete"]
        assert any(x["stage"]=="semantic" for x in invalid["diagnostics"])
        bad,diag=out/"strict.obj",out/"strict.diag.json"
        run("strict-refusal",[*base,"--strict","--safety-report="+str(out/"strict.safety.jsonl"),
                             "--diagnostic-facts="+str(diag),"-c",src,"-o",bad],1)
        strict=json.loads(diag.read_text())
        assert not bad.exists() and not strict["accepted"] and any(x["stage"]=="strict" for x in strict["diagnostics"])
    observation={"scope":"native-char-string-integer-conversion","fullNativeStrictSelfBootstrapAccepted":False,
                 "installedHeaders":a.installed,"negativeControlsExecuted":not a.installed,
                 "targetValidatedChecks":9,"integerConversionCases":96,
                 "productionPathCases":6,"decimalCalls":102,"typedWork":t["work"],
                 "dependencyWork":{k:d[k] for k in ("inputBytes","inputIdentities","probeAttempts")},
                 "objectBytes":obj.stat().st_size,"executableBytes":app.stat().st_size,"link":proof,
                 "ownerMaps":maps,"ownerUnmaps":unmaps,"unsupported":invalid,
                 "strictDiagnostics":strict,"actualActions":actions,"elapsedNs":time.monotonic_ns()-started}
    (out/"observation.json").write_text(json.dumps(observation,indent=2))
    print(json.dumps(observation))


if __name__=="__main__":
    main()
