#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual driver diagnostic record grammar and shared ELF/CFG unsigned bounds."""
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
    p.add_argument("--strace",default="/usr/bin/strace")
    p.add_argument("--fixture",choices=("records","bounds"),required=True)
    p.add_argument("--resume-after-compile",action="store_true")
    a=p.parse_args()
    driver=a.compiler.resolve(strict=True)
    sdk=driver.parent.parent
    root=Path(__file__).resolve().parents[2]
    fixture=root/"dev/tests/fixtures"/("native_driver_fact_records" if a.fixture=="records" else "native_elf_contents_bounds")
    out=a.directory.resolve()
    if a.resume_after_compile:
        assert a.fixture=="bounds" and out.is_dir() and not (out/"observation.json").exists()
        assert not any((out/(label+".exit")).exists() for label in ("internal-link","target","strict-refusal"))
    else:out.mkdir(parents=True,exist_ok=False)
    own=root/"dev/src"
    names=("support/driver_fact_records.h","support/driver_quoted_string.h",
           "support/utf8_prefix_length.h","support/quoted_byte_runs.h","preprocess/lexer/char_classes.h") if a.fixture=="records" else (
           "native/object/elf_contents_bounds.h","support/scalar_u64_order.h","support/cfg_switch_range.h")
    required={(own/name).resolve(strict=True) for name in names}
    base=[str(driver),"--backend=native","--target=linux","--compile-device=cpu",
          "-std=c++23","--sysroot="+str(sdk/"sysroot"),"-nostdinc","-nostdinc++",
          "-ffreestanding","--sdk-component=freestanding-runtime","-I",str(own),"-O0"]
    env={**os.environ,"LC_ALL":"C","NO_COLOR":"1","PATH":str(driver.parent)}
    for key in ("CX_CXX","CX_SCANNER","GCC_EXEC_PREFIX","COMPILER_PATH","CPATH",
                "C_INCLUDE_PATH","CPLUS_INCLUDE_PATH","LIBRARY_PATH","LD_LIBRARY_PATH"):
        env.pop(key,None)
    actions={}
    started=time.monotonic_ns()

    def run(label,argv,expected,events="execve,execveat,connect"):
        trace=out/(label+".trace")
        retained=a.resume_after_compile and label=="ordinary"
        if retained:
            r=subprocess.CompletedProcess(argv,int((out/(label+".exit")).read_text()),
                (out/(label+".stdout")).read_bytes(),(out/(label+".stderr")).read_bytes())
            elapsed=None # first failed observer did not publish the actual action's wall time
        else:
            before=time.monotonic_ns()
            r=subprocess.run([a.strace,"-f","-qq","-s","16384","-e","trace="+events,
                              "-o",str(trace),*map(os.fspath,argv)],cwd=out,env=env,capture_output=True,timeout=120)
            elapsed=time.monotonic_ns()-before
            (out/(label+".stdout")).write_bytes(r.stdout)
            (out/(label+".stderr")).write_bytes(r.stderr)
            (out/(label+".exit")).write_text(str(r.returncode))
        raw=trace.read_text()
        executed=re.findall(r'execve\("([^"]+)"',raw)
        actions[label]={"rc":r.returncode,"elapsedNs":elapsed,"actualExecves":executed,"retained":retained}
        assert executed==[os.fspath(argv[0])] and "execveat(" not in raw and "connect(" not in raw
        assert r.returncode==expected,(label,r.stderr)
        return r,raw

    src,obj=fixture/"main.cpp",out/"witness.obj"
    typed,deps=out/"typed.json",out/"deps.json"
    run("ordinary",[*base,"--typed-facts="+str(typed),"--dependency-facts="+str(deps),"-c",src,"-o",obj],0)
    t,d=json.loads(typed.read_text()),json.loads(deps.read_text())
    assert t["accepted"] and t["safety"]=="ordinary-native"
    assert d["accepted"] and d["complete"] and d["cacheable"] and d["objectBytes"]==obj.stat().st_size
    raw_inputs={x["path"] for x in d["inputs"]}
    raw_typed=set(t["dependencies"])|{str(src)}
    # Dependency facts preserve both written include spellings while
    # typed dependencies may list the physical identity once (#pragma once).
    # Retain each raw row and require it still identifies its real file.
    assert raw_typed<=raw_inputs
    for x in d["inputs"]:
        actual=Path(x["path"]).stat()
        assert (actual.st_dev,actual.st_ino,actual.st_size)==(x["device"],x["inode"],x["bytes"])
    for extra in raw_inputs-raw_typed:
        assert any(Path(extra).samefile(other) for other in raw_typed),extra
    physical={Path(x).resolve(strict=True) for x in t["dependencies"]}
    assert required<=physical and all(x in required or x.is_relative_to(sdk/"sysroot") for x in physical)
    assert {Path(x["path"]).resolve(strict=True) for x in d["inputs"]}==physical|{src.resolve(strict=True)}
    assert obj.read_bytes()[:6]==b"\x7fELF\x02\x01"
    app,facts=out/"witness.app",out/"link.json"
    run("internal-link",[*base,"--linker=cxclinker","--link-facts",facts,obj,"-o",app],0)
    proof=json.loads(facts.read_text())["proof"]
    assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"]
    assert proof["sdkCstdlibMembersDecoded"]==3
    if a.fixture=="records":assert proof["sdkCstdlibMembersSelected"]>=1
    else:assert proof["sdkCstdlibMembersSelected"]==0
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
    assert not active and maps==unmaps,(active,maps,unmaps)
    if a.fixture=="records":assert maps>0
    else:assert maps==0
    bad,diag=out/"strict.obj",out/"strict.diag.json"
    run("strict-refusal",[*base,"--strict","--safety-report="+str(out/"strict.safety.jsonl"),
                         "--diagnostic-facts="+str(diag),"-c",src,"-o",bad],1)
    strict=json.loads(diag.read_text())
    assert not bad.exists() and not strict["accepted"] and strict["complete"]
    assert any(x["stage"]=="strict" for x in strict["diagnostics"])
    observation={"scope":"native-driver-fact-record-escapes" if a.fixture=="records" else "native-shared-elf-cfg-u64-bounds",
                 "fullNativeStrictSelfBootstrapAccepted":False,"resumedAfterCompile":a.resume_after_compile,
                 "rawDependencyPaths":len(raw_inputs),"rawTypedPaths":len(raw_typed),
                 "canonicalInputPaths":len(physical|{src.resolve(strict=True)}),
                 "validatedGroups":11 if a.fixture=="records" else 4,
                 "verifiedWork":({"classifierQueries":512,"hexRecordQueries":1024,"hexAccepted":88,
                                  "simpleRecordQueries":256,"simpleAccepted":8,"depthBoundary":32}
                                 if a.fixture=="records" else
                                 {"unsignedBoundaryPairs":64,"pairHelperCalls":256,"fourWayQueries":4096,
                                  "fourWayScalarComparisons":12288,"cfgTransitions":8,"cfgTransitionCalls":16,
                                  "explicitContentsCases":4}),
                 "typedWork":t["work"],"dependencyWork":{k:d[k] for k in ("inputBytes","inputIdentities","probeAttempts")},
                 "objectBytes":obj.stat().st_size,"executableBytes":app.stat().st_size,"link":proof,
                 "ownerMaps":maps,"ownerUnmaps":unmaps,"strictDiagnostics":strict,
                 "actualActions":actions,"elapsedNs":time.monotonic_ns()-started}
    (out/"observation.json").write_text(json.dumps(observation,indent=2))
    print(json.dumps(observation))


if __name__=="__main__":
    main()
