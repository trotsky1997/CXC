#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual diagnostic record separator join and exact ELF char-to-byte table owner."""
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
    p.add_argument("--fixture",choices=("join","elf"),required=True)
    a=p.parse_args()
    driver=a.compiler.resolve(strict=True)
    sdk=driver.parent.parent
    root=Path(__file__).resolve().parents[2]
    fixture=root/"dev/tests/fixtures"/("native_diagnostic_record_join" if a.fixture=="join" else "native_elf_string_bytes")
    out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
    own=root/"dev/src"
    names=("support/driver_fact_records.h","support/driver_quoted_string.h",
           "support/utf8_prefix_length.h","support/quoted_byte_runs.h","preprocess/lexer/char_classes.h") if a.fixture=="join" else (
           "native/object/elf_string_bytes.h",)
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

    def run(label,argv,expected,events="execve,execveat,connect",expected_execves=None):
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
        assert executed==(expected_execves or [os.fspath(argv[0])]) and "execveat(" not in raw and "connect(" not in raw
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
    failure=None
    if a.fixture=="elf":
        # The only altered limit is that of this child and its exec'd
        # task-owned ELF. Source owner 8 MiB, actual destination allocation
        # cannot fit in the 14 MiB virtual-address limit. The parent and
        # host settings are untouched; no process ID is supplied.
        prlimit=Path("/usr/bin/prlimit").resolve(strict=True)
        cap=14*1024*1024
        limit_arg="--as="+str(cap)+":"+str(cap)
        failed,trace=run("allocation-failure",[prlimit,limit_arg,"--",app,"allocation-failure"],42,
                         "execve,execveat,connect,mmap,munmap,prlimit64",
                         [str(prlimit),str(app)])
        assert failed.stdout==failed.stderr==b""
        before,sep,body=trace.partition('execve("'+str(app)+'"')
        assert sep and "RLIMIT_AS" in before and limit_arg in before,before
        attempts=[(int(x[1]),x[2]) for x in re.finditer(
            r'\bmmap\(NULL, (\d+), .*MAP_ANONYMOUS.*\)\s+= (0x[0-9a-f]+|-1 ENOMEM)',body)]
        large=[x for x in attempts if x[0]>=8*1024*1024]
        assert len(large)==2 and large[0][1].startswith("0x") and large[1][1]=="-1 ENOMEM",large
        assert large[0][0]==large[1][0],large
        owner={};successful=release=0
        for line in body.splitlines():
            m=re.search(r'\bmmap\(NULL, (\d+), .*MAP_ANONYMOUS.*\)\s+= (0x[0-9a-f]+)',line)
            if m:
                size,address=int(m[1]),m[2]
                assert address not in owner
                owner[address]=size;successful+=1
            m=re.search(r'\bmunmap\((0x[0-9a-f]+), (\d+)\)\s+= 0',line)
            if m:
                address,size=m[1],int(m[2])
                assert owner.pop(address)==size;release+=1
        # Small Course EH arena is intentionally process-lifetime; exact
        # physical 1 MiB extent separately classified, never faked free.
        assert sorted(owner.values())==[1048576] and successful==release+1,(owner,successful,release)
        failure={"childAddressSpaceLimit":cap,"sourcePayloadBytes":8*1024*1024,
                 "actualAllocationExtent":large[0][0],"actualDestinationAllocation":"ENOMEM",
                 "typedBadAllocCaught":True,"unchangedDestinationAndSource":True,
                 "successfulMappings":successful,"ownerUnmaps":release,"processLifetimeEhArenaBytes":1048576}
    observation={"scope":"native-driver-diagnostic-record-join" if a.fixture=="join" else "native-elf-string-table-char-byte-transfer",
                 "fullNativeStrictSelfBootstrapAccepted":False,
                 "validatedGroups":7 if a.fixture=="join" else 4,
                 "verifiedWork":({"allByteValues":256,"examined":256,"replacements":1,
                                  "joinedRecords":2,"joinedSeparators":1,"repeatExamined":4,"repeatReplaced":3}
                                 if a.fixture=="join" else {"allByteValues":256,"copied":256,"reusedCopy":4,"emptyCopy":0}),
                 "typedWork":t["work"],
                 "dependencyWork":{k:d[k] for k in ("inputBytes","inputIdentities","probeAttempts")},
                 "objectBytes":obj.stat().st_size,"executableBytes":app.stat().st_size,"link":proof,
                 "ownerMaps":maps,"ownerUnmaps":unmaps,"allocationFailure":failure,
                 "actualActions":actions,"elapsedNs":time.monotonic_ns()-started}
    (out/"observation.json").write_text(json.dumps(observation,indent=2))
    print(json.dumps(observation))


if __name__=="__main__":
    main()
