#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual outer driver compile stream byte emission and sticky Native output failure."""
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
    a=p.parse_args()
    driver=a.compiler.resolve(strict=True)
    sdk=driver.parent.parent
    root=Path(__file__).resolve().parents[2]
    fixture=root/"dev/tests/fixtures/native_driver_compile_stream"
    out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
    own=root/"dev/src"
    names=("support/driver_compile_stream.h","support/byte_output.h","support/driver_fact_records.h",
           "support/driver_quoted_string.h","support/driver_base64_string.h",
           "support/utf8_prefix_length.h","support/quoted_byte_runs.h","preprocess/lexer/char_classes.h")
    required={(own/name).resolve(strict=True) for name in names}
    base=[str(driver),"--backend=native","--target=linux","--compile-device=cpu",
          "-std=c++23","--sysroot="+str(sdk/"sysroot"),"-nostdinc","-nostdinc++",
          "-ffreestanding","--sdk-component=freestanding-runtime","-I",str(own),"-O0"]
    readonly=out/"readonly.txt"
    readonly.write_bytes(b"owned-read-only-data")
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
    assert proof["sdkOutputMembersDecoded"]==proof["sdkOutputMembersSelected"]==1
    assert app.read_bytes()[:6]==b"\x7fELF\x02\x01" and proof["executableBytes"]==app.stat().st_size
    result,raw=run("target",[app],42,"execve,execveat,connect,mmap,munmap,openat,close,write")
    # Exact pre-existing encoding policy: unicode-all control escape,
    # valid UTF8 copied, embedded NUL/high invalid bytes base64.
    slash=bytes([92])
    expected_stdout=(b'{"schema":"cxc.compile-stream-test.v1","stdoutBytes":7,"stdoutEncoding":"utf-8","stdout":"a'
                     +slash+b'"'+slash+slash+slash+b'u000a'+bytes([0x7f,0xc3,0xa9])
                     +b'","stderrBytes":6,"stderrEncoding":"base64","stderr":"Zm9vAP+A","emptyBytes":0,"emptyEncoding":"utf-8","empty":""}'+bytes([10]))
    expected_stderr=b"cxc: diagnostic -17 18446744073709551615\n"
    assert result.stdout==expected_stdout,(result.stdout,expected_stdout)
    assert result.stderr==expected_stderr,(result.stderr,expected_stderr)
    decoded=json.loads(result.stdout)
    assert decoded["stdout"]=='a"\\\n\x7f\u00e9' and decoded["stderr"]=="Zm9vAP+A" and decoded["empty"]==""
    assert readonly.read_bytes()==b"owned-read-only-data"
    opens=re.findall(r'openat\([^\n]*"readonly\.txt", O_RDONLY[^\n]*\)\s+= (\d+)',raw)
    assert len(opens)==1,raw
    assert len(re.findall(r'\bclose\('+opens[0]+r'\)\s+= 0',raw))==1,raw
    totals={1:0,2:0};writes={1:0,2:0}
    for m in re.finditer(r'\bwrite\((\d+),[^\n]*\)\s+= (\d+)',raw):
        fd,count=int(m[1]),int(m[2])
        assert fd in totals,raw
        totals[fd]+=count;writes[fd]+=1
    assert totals=={1:len(expected_stdout),2:len(expected_stderr)},(totals,raw)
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
    observation={"scope":"native-driver-compile-stream-output","fullNativeStrictSelfBootstrapAccepted":False,
                 "validatedGroups":6,"stdoutBytes":len(result.stdout),"stderrBytes":len(result.stderr),
                 "stdoutWrites":writes[1],"stderrWrites":writes[2],"readOnlyFilePreserved":True,
                 "stickyFailureVerified":True,"typedWork":t["work"],
                 "dependencyWork":{k:d[k] for k in ("inputBytes","inputIdentities","probeAttempts")},
                 "objectBytes":obj.stat().st_size,"executableBytes":app.stat().st_size,"link":proof,
                 "ownerMaps":maps,"ownerUnmaps":unmaps,"actualActions":actions,"elapsedNs":time.monotonic_ns()-started}
    (out/"observation.json").write_text(json.dumps(observation,indent=2))
    print(json.dumps(observation))


if __name__=="__main__":
    main()
