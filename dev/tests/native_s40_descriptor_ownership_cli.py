#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual selected ordinary Native shared Linux descriptor primitive witness."""
import argparse
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import time


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True)
    p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--strace",default="strace")
    a=p.parse_args()
    driver=a.compiler.resolve(strict=True); sdk=driver.parent.parent
    evidence=a.directory.resolve();evidence.mkdir(parents=True,exist_ok=True)
    src=Path(__file__).resolve().parent/"fixtures/native_descriptor_ownership/main.cpp"
    env={**os.environ,"NO_COLOR":"1","LC_ALL":"C"}
    start=time.monotonic()
    observations={}
    with tempfile.TemporaryDirectory(prefix="native-descriptor-",dir=evidence) as work:
        root=Path(work).resolve()
        def run(label,argv,expected,trace_set="execve"):
            trace=root/(label+".trace")
            before=time.monotonic()
            r=subprocess.run([a.strace,"-f","-e","trace="+trace_set,"-s","16384","-o",str(trace),
                              *map(str,argv)],cwd=root,env=env,capture_output=True,text=True,timeout=120)
            raw=trace.read_text()
            shutil.copyfile(trace,evidence/trace.name)
            for suffix,value in ((".stdout",r.stdout),(".stderr",r.stderr),(".exit",str(r.returncode))):
                (evidence/(label+suffix)).write_text(value)
            assert r.returncode==expected,(label,r)
            actual=re.findall(r'execve\("([^"]+)"',raw)
            assert actual==[str(argv[0])],(label,actual)
            observations[label]={"rc":r.returncode,"elapsedSeconds":time.monotonic()-before}
            return r.stdout,raw
        inspect,_=run("inspect",[driver,"sdk","inspect","--root",sdk,"--target","linux-x64",
                                  "--json","--component","system"],0)
        selected=json.loads(inspect); component=selected["components"]["system"]
        archive=Path(component["archive"])
        assert selected["selectedComponents"]==["core","system"] and component["archiveMembers"]==1
        assert archive.is_file() and archive.stat().st_size==component["archiveBytes"]
        base=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
              "--sysroot="+str(sdk/"sysroot"),"--sdk-component=system","-nostdinc","-nostdinc++","-O0"]
        obj,app,facts=root/"witness.obj",root/"witness.app",root/"link.json"
        run("compile",[*base,"-c",src,"-o",obj],0)
        run("link",[*base,"--linker=cxclinker","--link-facts",facts,obj,"-o",app],0)
        proof=json.loads(facts.read_text())["proof"]
        assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"]
        assert proof["sdkSystemArchive"]==str(archive) and proof["sdkSystemMembersDecoded"]==proof["sdkSystemMembersSelected"]==1
        assert obj.read_bytes()[:6]==app.read_bytes()[:6]==b"\x7fELF\x02\x01"
        assert proof["executableBytes"]==app.stat().st_size
        shutil.copyfile(facts,evidence/facts.name)
        output,trace=run("target",[app],42,"execve,fcntl,dup2,close,openat,read,write")
        assert output=="" and (evidence/"target.stderr").read_text()==""
        assert (root/"source.bin").read_bytes()==b"AD" and (root/"target.bin").read_bytes()==b"BC"
        # The actual child made three dup2 operations: one deliberate failure,
        # one real atomic replacement and one same-descriptor no-op. No
        # fabricated EINTR injection; the bounded retry implementation is
        # reviewed source behavior, not a measured interrupted syscall.
        duplicate_calls=[line for line in trace.splitlines() if "F_DUPFD_CLOEXEC" in line]
        dup2_calls=[line for line in trace.splitlines() if re.search(r'\bdup2\(',line)]
        assert len(duplicate_calls)==2 and any("EBADF" in line for line in duplicate_calls),duplicate_calls
        assert len(dup2_calls)==3 and sum("EBADF" in line for line in dup2_calls)==1,dup2_calls
        flag_calls=[line for line in trace.splitlines() if "F_GETFD" in line]
        assert len(flag_calls)==7 and sum("EBADF" in line for line in flag_calls)==1,flag_calls
        close_calls=[line for line in trace.splitlines() if re.search(r'\bclose\(',line)]
        assert len(close_calls)==6,close_calls
        summary={"scope":"ordinary-native-descriptor-runtime","fullNativeStrictSelfBootstrapAccepted":False,
                 "selected":component,"objectBytes":obj.stat().st_size,"executableBytes":app.stat().st_size,
                 "link":proof,"actualFileBytes":{"source":"AD","target":"BC"},"ambientOutputBytes":0,
                 "actualSyscalls":{"duplicate":duplicate_calls,"dup2":dup2_calls,"flags":flag_calls,"close":close_calls},
                 "observedWork":{"inspect":1,"compile":1,"link":1,"target":1},
                 "actions":observations,"elapsedSeconds":time.monotonic()-start}
        (evidence/"observation.json").write_text(json.dumps(summary,indent=2))
        print(json.dumps(summary))


if __name__=="__main__":
    main()
