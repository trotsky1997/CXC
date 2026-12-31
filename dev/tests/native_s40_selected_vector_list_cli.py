#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual selected finite vector list construction from compiler-owned const backing."""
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
    p.add_argument("--strace", default="/usr/bin/strace")
    a = p.parse_args()
    driver = a.compiler.resolve(strict=True)
    sdk = driver.parent.parent
    out = a.directory.resolve()
    out.mkdir(parents=True, exist_ok=False)
    fixture = Path(__file__).resolve().parent / "fixtures/native_selected_vector_list"
    base = [str(driver), "--backend=native", "--target=linux", "--compile-device=cpu",
            "-std=c++23", "--sysroot=" + str(sdk / "sysroot"), "-nostdinc", "-nostdinc++",
            "-ffreestanding", "--sdk-component=freestanding-runtime", "-O0"]
    env = {**os.environ, "LC_ALL": "C", "NO_COLOR": "1", "PATH": str(driver.parent)}
    for key in ("CX_CXX", "CX_SCANNER", "GCC_EXEC_PREFIX", "COMPILER_PATH", "CPATH",
                "C_INCLUDE_PATH", "CPLUS_INCLUDE_PATH", "LIBRARY_PATH", "LD_LIBRARY_PATH"):
        env.pop(key, None)
    actions = {}
    started = time.monotonic_ns()

    def run(label, argv, expected, events="execve,execveat,connect"):
        trace = out / (label + ".trace")
        begin = time.monotonic_ns()
        r = subprocess.run([a.strace, "-f", "-qq", "-s", "16384", "-e", "trace=" + events,
                            "-o", str(trace), *map(os.fspath, argv)],
                           cwd=out, env=env, capture_output=True, timeout=120)
        elapsed = time.monotonic_ns()-begin
        (out / (label + ".stdout")).write_bytes(r.stdout)
        (out / (label + ".stderr")).write_bytes(r.stderr)
        (out / (label + ".exit")).write_text(str(r.returncode))
        raw = trace.read_text()
        executed = re.findall(r'execve\("([^"]+)"', raw)
        actions[label] = {"rc": r.returncode, "elapsedNs": elapsed, "actualExecves": executed}
        assert executed == [os.fspath(argv[0])] and "execveat(" not in raw and "connect(" not in raw
        assert r.returncode == expected, (label,r.stderr)
        return r,raw

    src,obj=fixture/"main.cpp",out/"witness.obj"
    typed,deps=out/"typed.json",out/"deps.json"
    run("selected-ordinary",[*base,"--typed-facts="+str(typed),"--dependency-facts="+str(deps),"-c",src,"-o",obj],0)
    t,d=json.loads(typed.read_text()),json.loads(deps.read_text())
    assert t["accepted"] and t["safety"]=="ordinary-native"
    assert d["accepted"] and d["complete"] and d["cacheable"]
    assert {x["path"] for x in d["inputs"]} == set(t["dependencies"]) | {str(src)}
    assert all(Path(x).is_relative_to(sdk/"sysroot") for x in t["dependencies"])
    for selected_header in ("freestanding-vector/include/cx/native_vector.hpp",
                            "freestanding-string/include/cx/native_char_string.hpp",
                            "freestanding-headers/include/initializer_list"):
        assert str(sdk/"sysroot/usr/lib/cxc"/selected_header) in t["dependencies"],t["dependencies"]
    assert obj.read_bytes()[:6]==b"\x7fELF\x02\x01" and d["objectBytes"]==obj.stat().st_size
    app,facts=out/"witness.app",out/"link.json"
    run("internal-link",[*base,"--linker=cxclinker","--link-facts",facts,obj,"-o",app],0)
    proof=json.loads(facts.read_text())["proof"]
    assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"]
    assert proof["sdkCstdlibMembersDecoded"]==3 and proof["sdkCstdlibMembersSelected"]>=1
    assert app.read_bytes()[:6]==b"\x7fELF\x02\x01" and proof["executableBytes"]==app.stat().st_size
    result,raw=run("actual-target",[app],42,"execve,execveat,connect,mmap,munmap")
    assert result.stdout==result.stderr==b""
    active={}
    maps=unmaps=0
    for line in raw.splitlines():
        m=re.search(r'\bmmap\(NULL, (\d+), .*MAP_ANONYMOUS.*\)\s+= (0x[0-9a-f]+)',line)
        if m:
            size,address=int(m[1]),m[2]
            assert address not in active
            active[address]=size
            maps+=1
        m=re.search(r'\bmunmap\((0x[0-9a-f]+), (\d+)\)\s+= 0',line)
        if m:
            address,size=m[1],int(m[2])
            assert active.pop(address)==size
            unmaps+=1
    assert maps==unmaps and maps>0 and not active
    negative=out/"narrowing.obj"
    diagnostic=out/"narrowing.diag.json"
    run("narrowing",[*base,"--diagnostic-facts="+str(diagnostic),"-c",fixture/"narrowing.cpp","-o",negative],1)
    assert not negative.exists()
    narrowing=json.loads(diagnostic.read_text())
    assert not narrowing["accepted"] and narrowing["complete"]
    assert any(x["stage"]=="semantic" and "narrow" in x["message"].lower() for x in narrowing["diagnostics"]),narrowing
    strict_obj,strict_diag=out/"strict.obj",out/"strict.diag.json"
    run("strict-refusal",[*base,"--strict","--safety-report="+str(out/"strict.safety.jsonl"),
                           "--diagnostic-facts="+str(strict_diag),"-c",src,"-o",strict_obj],1)
    strict=json.loads(strict_diag.read_text())
    assert not strict_obj.exists() and not strict["accepted"]
    assert any(x["stage"]=="strict" for x in strict["diagnostics"])
    observation={"scope":"native-selected-finite-vector-list",
                 "fullNativeStrictSelfBootstrapAccepted":False,
                 "targetValidatedChecks":14,"objectBytes":obj.stat().st_size,
                 "typedWork":t["work"],"dependencyWork":{k:d[k] for k in ("inputBytes","inputIdentities","probeAttempts")},
                 "executableBytes":app.stat().st_size,"link":proof,
                 "mallocMappings":maps,"freeMappings":unmaps,"narrowing":narrowing,
                 "strictDiagnostics":strict,"actualActions":actions,"elapsedNs":time.monotonic_ns()-started}
    (out/"observation.json").write_text(json.dumps(observation,indent=2))
    print(json.dumps(observation))


if __name__=="__main__":
    main()
