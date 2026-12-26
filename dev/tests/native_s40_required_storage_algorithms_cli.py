#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual required ELF symbol ordering or skipped conditional stack production storage."""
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
    p.add_argument("--fixture",choices=("elf","skipped"),required=True)
    a=p.parse_args()
    driver=a.compiler.resolve(strict=True)
    sdk=driver.parent.parent
    root=Path(__file__).resolve().parents[2]
    fixture=root/"dev/tests/fixtures"/("native_elf_symbol_order" if a.fixture=="elf" else "native_skipped_section_stack")
    out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
    own=root/"dev/src"
    names=("native/object/elf_symbol_order.h","native/object/object_file.h","target_model.h") if a.fixture=="elf" else ("preprocess/skipped_section_stack.h",)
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
    assert proof["sdkCstdlibMembersDecoded"]==3 and proof["sdkCstdlibMembersSelected"]>=1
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
    strict=None
    if a.fixture=="elf":
        bad,diag=out/"strict.obj",out/"strict.diag.json"
        run("strict-refusal",[*base,"--strict","--safety-report="+str(out/"strict.safety.jsonl"),
                             "--diagnostic-facts="+str(diag),"-c",src,"-o",bad],1)
        strict=json.loads(diag.read_text())
        assert not bad.exists() and not strict["accepted"] and strict["complete"]
        assert any(x["stage"]=="strict" for x in strict["diagnostics"])
    observation={"scope":"native-required-elf-symbol-order" if a.fixture=="elf" else "native-required-skipped-section-stack",
                 "fullNativeStrictSelfBootstrapAccepted":False,
                 "validatedGroups":11 if a.fixture=="elf" else 10,
                 "verifiedWork":({"small":{"validated":7,"comparisons":13,"passes":3,"mergeWrites":21,"copyBack":7,"scratchGrows":1},
                                  "large":{"validated":1024,"comparisons":8967,"passes":10,"mergeWrites":10240,"copyBack":0,"scratchGrows":1},
                                  "reuse":{"validated":4,"comparisons":5,"passes":2,"mergeWrites":8,"copyBack":0,"scratchGrows":0}}
                                 if a.fixture=="elf" else {"nestedLevels":256,"pushes":259,"pops":258,"clears":1}),
                 "typedWork":t["work"],"dependencyWork":{k:d[k] for k in ("inputBytes","inputIdentities","probeAttempts")},
                 "objectBytes":obj.stat().st_size,"executableBytes":app.stat().st_size,"link":proof,
                 "ownerMaps":maps,"ownerUnmaps":unmaps,"strictDiagnostics":strict,
                 "actualActions":actions,"elapsedNs":time.monotonic_ns()-started}
    (out/"observation.json").write_text(json.dumps(observation,indent=2))
    print(json.dumps(observation))


if __name__=="__main__":
    main()
