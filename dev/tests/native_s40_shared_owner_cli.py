#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual typed strong-only owner source, not a concurrent owner claim."""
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
    p.add_argument("--strace",default="/usr/bin/strace")
    a=p.parse_args()
    driver = a.compiler.resolve(strict=True)
    sdk = driver.parent.parent
    out = a.directory.resolve()
    out.mkdir(parents=True,exist_ok=False)
    root=Path(__file__).resolve().parents[2]
    fixture=root/"dev/tests/fixtures/native_shared_owner"
    required={(root/"sdk/runtime/include/cx"/n).resolve(strict=True)
              for n in ("native_shared_ptr.hpp","native_shared_count.hpp")}
    required.add((fixture/"model.hpp").resolve(strict=True))
    base=[str(driver),"--backend=native","--target=linux","--compile-device=cpu",
          "-std=c++23","--sysroot="+str(sdk/"sysroot"),"-nostdinc","-nostdinc++",
          "-ffreestanding","--sdk-component=freestanding-runtime","-O0"]
    env = {**os.environ, "LC_ALL": "C", "NO_COLOR": "1", "PATH": str(driver.parent)}
    for key in ("CX_CXX", "CX_SCANNER", "GCC_EXEC_PREFIX", "COMPILER_PATH", "CPATH",
                "C_INCLUDE_PATH", "CPLUS_INCLUDE_PATH", "LIBRARY_PATH", "LD_LIBRARY_PATH"):
        env.pop(key, None)
    actions = {}
    started = time.monotonic_ns()

    def run(label, argv, expected, events="execve,execveat,connect"):
        trace = out / (label + ".trace")
        begin=time.monotonic_ns()
        r=subprocess.run([a.strace,"-f","-qq","-s","16384","-e","trace="+events,
                          "-o",str(trace),*map(os.fspath,argv)],cwd=out,env=env,capture_output=True,timeout=120)
        elapsed=time.monotonic_ns()-begin
        (out/(label+".stdout")).write_bytes(r.stdout)
        (out/(label+".stderr")).write_bytes(r.stderr)
        (out/(label+".exit")).write_text(str(r.returncode))
        raw = trace.read_text()
        executed = re.findall(r'execve\("([^"]+)"', raw)
        actions[label] = {"rc": r.returncode, "elapsedNs": elapsed, "actualExecves": executed}
        assert executed == [os.fspath(argv[0])] and "execveat(" not in raw and "connect(" not in raw
        assert r.returncode == expected, (label,r.stderr)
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
    dis=subprocess.run(["/usr/bin/objdump","-d",str(obj)],capture_output=True,text=True,check=True).stdout
    (out/"witness.disassembly.txt").write_text(dis)
    cas=[line.strip() for line in dis.splitlines() if re.search(r"\block\s+cmpxchg",line)]
    xadd=[line.strip() for line in dis.splitlines() if re.search(r"\block\s+xadd",line)]
    assert cas and xadd
    app,facts=out/"witness.app",out/"link.json"
    run("internal-link",[*base,"--linker=cxclinker","--link-facts",facts,obj,"-o",app],0)
    proof=json.loads(facts.read_text())["proof"]
    assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"]
    assert proof["sdkMemoryMembersDecoded"]==proof["sdkMemoryMembersSelected"]==1
    assert app.read_bytes()[:6]==b"\x7fELF\x02\x01" and proof["executableBytes"]==app.stat().st_size
    result,raw=run("actual-target",[app],42,"execve,execveat,connect,mmap,munmap")
    assert result.stdout==result.stderr==b""
    active={}
    events=[]
    for line in raw.splitlines():
        m=re.search(r'\bmmap\(NULL, (\d+), .*MAP_ANONYMOUS.*\)\s+= (0x[0-9a-f]+)',line)
        if m:
            size,address=int(m[1]),m[2]
            assert address not in active
            active[address]=size
            events.append(("map",address,size))
        m=re.search(r'\bmunmap\((0x[0-9a-f]+), (\d+)\)\s+= 0',line)
        if m:
            address,size=m[1],int(m[2])
            assert active.pop(address)==size
            events.append(("unmap",address,size))
    # One reserved string, one block per make_shared attempt, and the
    # thrown int. The current EH provider releases the individual
    # exception block after handling. Its LP64 size includes the
    # 16-byte allocation header and the 80-byte exception header.
    assert [e[0] for e in events]==["map","map","unmap","map","map","unmap","unmap","map","unmap","unmap"],events
    assert events[1][2]==events[3][2]==events[7][2],events
    for acquired,released in ((0,9),(1,2),(3,5),(4,6),(7,8)):
        assert events[acquired][1:]==events[released][1:],events
    assert events[4][2]==112 and not active,events
    assert proof["runtimeSupportObjects"]==1 and proof["runtimeEhMembers"]>=1
    # The original raw case takes a stack address. Its constructor is
    # well-formed but running the destructor would violate delete's
    # allocation precondition. Test adoption of a real new expression in
    # native_s40_weak_owner_cli.py.
    raw_obj=out/"raw.obj"
    run("raw",[*base,"-c",fixture/"raw.cpp","-o",raw_obj],0)
    assert raw_obj.read_bytes().startswith(b"\x7fELF")
    negatives={}
    for name in ("array","incomplete"):
        bad=out/(name+".obj")
        diag=out/(name+".diag.json")
        run(name,[*base,"--diagnostic-facts="+str(diag),"-c",fixture/(name+".cpp"),"-o",bad],1)
        diagnostic=json.loads(diag.read_text())
        assert not bad.exists() and not diagnostic["accepted"] and diagnostic["complete"]
        assert any(x["stage"]=="semantic" for x in diagnostic["diagnostics"])
        negatives[name]=diagnostic
    bad,diag=out/"strict.obj",out/"strict.diag.json"
    run("strict-refusal",[*base,"--strict","--safety-report="+str(out/"strict.safety.jsonl"),
                         "--diagnostic-facts="+str(diag),"-c",src,"-o",bad],1)
    strict=json.loads(diag.read_text())
    assert not bad.exists() and not strict["accepted"] and any(x["stage"]=="strict" for x in strict["diagnostics"])
    observation={"scope":"native-typed-strong-owner-source","fullNativeStrictSelfBootstrapAccepted":False,
                 "concurrentOwnerProved":False,"targetValidatedChecks":15,
                 "completedConcreteLifetimes":2,"failedConcreteConstruction":1,
                 "ownerAllocationMaps":4,"ownerAllocationUnmaps":4,
                 "oneBlockPerMakeSharedBytes":events[1][2],"exceptionBlockBytes":events[4][2],
                 "processLifetimeEhArenaBytes":0,"liveMappings":len(active),
                 "physicalLockedCompareExchange":cas,"physicalLockedExchangeAdd":xadd,
                 "typedWork":t["work"],"dependencyWork":{k:d[k] for k in ("inputBytes","inputIdentities","probeAttempts")},
                 "objectBytes":obj.stat().st_size,"executableBytes":app.stat().st_size,"link":proof,
                 "unsupported":negatives,"strictDiagnostics":strict,"actualActions":actions,"elapsedNs":time.monotonic_ns()-started}
    (out/"observation.json").write_text(json.dumps(observation,indent=2))
    print(json.dumps(observation))

if __name__=="__main__":
    main()
