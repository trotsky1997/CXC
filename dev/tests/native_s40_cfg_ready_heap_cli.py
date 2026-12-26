#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual CFG min-rank heap on the genuine constrained owner."""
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
    p.add_argument("--vector-receipt",required=True,type=Path)
    p.add_argument("--overlay",required=True,type=Path,
                   help="fresh Linux-internal overlay of exact immutable direct source snapshot")
    p.add_argument("--snapshot",required=True,type=Path,
                   help="prior actual vector/stdexcept source snapshot, not current split ABI")
    p.add_argument("--strace",default="/usr/bin/strace")
    a=p.parse_args()
    driver=a.compiler.resolve(strict=True)
    sdk=driver.parent.parent
    root=Path(__file__).resolve().parents[2]
    out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
    prior=json.loads(a.vector_receipt.resolve(strict=True).read_text())
    assert prior["scope"]=="native-constrained-vector-owner-source" and prior["actualActions"]["target"]["rc"]==42
    assert prior["actualActions"]["ordinary"]["actualExecves"]==[str(driver)]
    assert prior["link"]["accepted"]
    provider=Path(prior["retainedStdexceptObject"]).resolve(strict=True)
    assert provider.stat().st_size==prior["retainedStdexceptBytes"] and provider.read_bytes()[:6]==b"\x7fELF\x02\x01"
    snapshot=a.snapshot.resolve(strict=True)
    overlay=a.overlay.resolve()
    (overlay/"cx").mkdir(parents=True,exist_ok=False)
    own=snapshot/"sdk/runtime/include/cx"
    # The prior actual provider and vector source gate predate the
    # later stdexcept ABI split. Use exactly the archived matching
    # source header closure, not symlinks to live mutable source.
    names=("native_vector.hpp","native_char_string.hpp","native_stdexcept.hpp")
    allowed={(own/n).resolve(strict=True) for n in names}
    for n in names:
        (overlay/"cx"/n).symlink_to((own/n).resolve(strict=True))
    wrapper=(snapshot/"sdk/native-minimal/freestanding-stdexcept/include/stdexcept").resolve(strict=True)
    (overlay/"stdexcept").symlink_to(wrapper)
    allowed.add(wrapper)
    heap=(root/"dev/src/support/cfg_ready_queue.h").resolve(strict=True)
    allowed.add(heap)
    src=root/"dev/tests/fixtures/native_cfg_ready_queue/main.cpp"
    base=[str(driver),"--backend=native","--target=linux","--compile-device=cpu",
          "-std=c++23","--sysroot="+str(sdk/"sysroot"),"-nostdinc","-nostdinc++",
          "-ffreestanding","--sdk-component=freestanding-runtime","-I",str(overlay),"-O0"]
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

    obj,typed,deps=out/"witness.obj",out/"typed.json",out/"deps.json"
    run("ordinary",[*base,"--typed-facts="+str(typed),"--dependency-facts="+str(deps),"-c",src,"-o",obj],0)
    t,d=json.loads(typed.read_text()),json.loads(deps.read_text())
    assert t["accepted"] and t["safety"]=="ordinary-native"
    assert d["accepted"] and d["complete"] and d["cacheable"] and d["objectBytes"]==obj.stat().st_size
    assert {x["path"] for x in d["inputs"]}==set(t["dependencies"])|{str(src)}
    physical={Path(x).resolve(strict=True) for x in t["dependencies"]}
    assert allowed<=physical and all(x in allowed or x.is_relative_to(sdk/"sysroot") for x in physical)
    assert {Path(x["path"]).resolve(strict=True) for x in d["inputs"]}==physical|{src.resolve(strict=True)}
    assert obj.read_bytes()[:6]==b"\x7fELF\x02\x01"
    app,facts=out/"witness.app",out/"link.json"
    run("internal-link",[*base,"--linker=cxclinker","--link-facts",facts,obj,provider,"-o",app],0)
    proof=json.loads(facts.read_text())["proof"]
    assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"]
    assert proof["sdkMemoryMembersDecoded"]==proof["sdkMemoryMembersSelected"]==1
    assert proof["sdkOutputMembersDecoded"]==proof["sdkOutputMembersSelected"]==1
    assert app.read_bytes()[:6]==b"\x7fELF\x02\x01" and proof["executableBytes"]==app.stat().st_size
    result,raw=run("target",[app],42,"execve,execveat,connect,mmap,munmap")
    assert result.stderr==b"" and re.fullmatch(rb"\d+ \d+ \d+ \d+ \d+\n",result.stdout),result
    pushes,pops,compares,writes,peak=map(int,result.stdout.split())
    assert pushes==pops==1031 and peak==1024 and 0<compares<=1031*30 and 0<writes<=1031*22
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
    bad,diag=out/"strict.obj",out/"strict.diag.json"
    run("strict-refusal",[*base,"--strict","--safety-report="+str(out/"strict.safety.jsonl"),
                         "--diagnostic-facts="+str(diag),"-c",src,"-o",bad],1)
    strict=json.loads(diag.read_text())
    assert not bad.exists() and not strict["accepted"] and any(x["stage"]=="strict" for x in strict["diagnostics"])
    observation={"scope":"native-cfg-ready-min-rank-heap","fullNativeStrictSelfBootstrapAccepted":False,
                 "targetValidatedChecks":8,"heapWork":{"pushes":pushes,"pops":pops,"comparisons":compares,
                     "siftWrites":writes,"peakSize":peak},"actualDagBlocks":8,"actualDagEdges":7,
                 "typedWork":t["work"],"dependencyWork":{k:d[k] for k in ("inputBytes","inputIdentities","probeAttempts")},
                 "objectBytes":obj.stat().st_size,"executableBytes":app.stat().st_size,"link":proof,
                 "ownerMaps":maps,"ownerUnmaps":unmaps,"retainedStdexceptObject":str(provider),"matchingDirectSourceSnapshot":str(snapshot),
                 "strictDiagnostics":strict,"actualActions":actions,"elapsedNs":time.monotonic_ns()-started}
    (out/"observation.json").write_text(json.dumps(observation,indent=2))
    print(json.dumps(observation))


if __name__=="__main__":
    main()
