#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Distinct actual cross-TU argv handoff, not another broad vector gate."""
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
    fixture = Path(__file__).resolve().parent / "fixtures/native_selected_argv_handoff"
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

    objects, units = [],{}
    for name in ("caller","callee"):
        src,obj = fixture / (name + ".cpp"),out / (name + ".obj")
        typed,deps = out / (name + ".typed.json"),out / (name + ".deps.json")
        run(name,[*base,"--typed-facts="+str(typed),"--dependency-facts="+str(deps),"-c",src,"-o",obj],0)
        t,d = json.loads(typed.read_text()),json.loads(deps.read_text())
        assert t["accepted"] and t["safety"]=="ordinary-native"
        assert d["accepted"] and d["complete"] and d["cacheable"]
        assert {x["path"] for x in d["inputs"]} == set(t["dependencies"]) | {str(src)}
        assert all(Path(x).is_relative_to(sdk / "sysroot") for x in t["dependencies"])
        if name=="caller":
            assert str(sdk/"sysroot/usr/lib/cxc/freestanding-vector/include/cx/native_vector.hpp") in t["dependencies"]
            assert str(sdk/"sysroot/usr/lib/cxc/freestanding-string/include/cx/native_char_string.hpp") in t["dependencies"]
        else:
            assert not t["dependencies"]
        assert obj.read_bytes()[:6]==b"\x7fELF\x02\x01" and d["objectBytes"]==obj.stat().st_size
        units[name]={"objectBytes":obj.stat().st_size,"typedWork":t["work"],
                     "dependencyWork":{k:d[k] for k in ("inputBytes","inputIdentities","probeAttempts")}}
        objects.append(obj)
    app,facts=out/"handoff.app",out/"link.json"
    run("internal-link",[*base,"--linker=cxclinker","--link-facts",facts,*objects,"-o",app],0)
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
    observation={"scope":"native-selected-cross-tu-argv-handoff",
                 "fullNativeStrictSelfBootstrapAccepted":False,
                 "actualHandoffArguments":5,"actualPointerTableEntries":6,
                 "units":units,"executableBytes":app.stat().st_size,"link":proof,
                 "mallocMappings":maps,"freeMappings":unmaps,
                 "actualActions":actions,"elapsedNs":time.monotonic_ns()-started}
    (out/"observation.json").write_text(json.dumps(observation,indent=2))
    print(json.dumps(observation))


if __name__=="__main__":
    main()
