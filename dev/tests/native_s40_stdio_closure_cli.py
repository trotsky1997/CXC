#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Scoped actual existing freestanding stdio source closure, no partial SDK install.

A genuine compile/link refusal is a BLOCKED result (exit 2), never a
passing implementation gate. Only all real objects, actual link, target
42 and physical file bytes establish the scoped ordinary Native witness.
"""
import argparse
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import time

# Existing real stdio TU first, direct actual dependency providers.
RUNTIME = ("stdio.cpp","host.cpp","sync.cpp","wide_multibyte.cpp","utf8.cpp","utf32.cpp")


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True,help="actual selected freestanding-errno SDK driver")
    p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--strace",default="strace")
    a=p.parse_args()
    driver=a.compiler.resolve(strict=True); sdk=driver.parent.parent
    evidence=a.directory.resolve();evidence.mkdir(parents=True,exist_ok=True)
    project=Path(__file__).resolve().parents[2]
    runtime=project/"sdk/runtime"
    witness=Path(__file__).resolve().parent/"fixtures/native_stdio_descriptor/main.cpp"
    env={**os.environ,"NO_COLOR":"1","LC_ALL":"C"}
    start=time.monotonic()
    actions=[]
    output={"scope":"ordinary-native-actual-freestanding-stdio-closure",
            "fullNativeStrictSelfBootstrapAccepted":False,"installedStdioComponent":False,
            "requiredRuntimeSources":[str(runtime/name) for name in RUNTIME],
            "acceptedObjects":[],"actions":actions}
    with tempfile.TemporaryDirectory(prefix="native-stdio-",dir=evidence) as work:
        root=Path(work).resolve()
        def run(label,argv,kind,trace_set="execve"):
            trace=root/(label+".trace");before=time.monotonic()
            r=subprocess.run([a.strace,"-f","-e","trace="+trace_set,"-s","16384","-o",str(trace),
                              *map(str,argv)],cwd=root,env=env,capture_output=True,text=True,timeout=180)
            raw=trace.read_text();shutil.copyfile(trace,evidence/trace.name)
            for suffix,value in ((".stdout",r.stdout),(".stderr",r.stderr),(".exit",str(r.returncode))):
                (evidence/(label+suffix)).write_text(value)
            assert re.findall(r'execve\("([^"]+)"',raw)==[str(argv[0])],(label,raw)
            actions.append({"step":label,"kind":kind,"rc":r.returncode,"argv":list(map(str,argv)),
                            "elapsedSeconds":time.monotonic()-before})
            return r
        def finish(status,blocked_at=None):
            output["status"]=status
            if blocked_at is not None:output["blockedAt"]=blocked_at
            output["observedWork"]={k:sum(row["kind"]==k for row in actions)
                                   for k in ("inspect","compile","link","target")}
            output["elapsedSeconds"]=time.monotonic()-start
            (evidence/"observation.json").write_text(json.dumps(output,indent=2))
            print(json.dumps(output))
            return 0 if status=="accepted-scoped-ordinary-native" else 2
        selected=run("inspect",[driver,"sdk","inspect","--root",sdk,"--target","linux-x64",
                               "--json","--component","freestanding-errno"],"inspect")
        assert selected.returncode==0,selected.stderr
        report=json.loads(selected.stdout)
        assert report["selectedComponents"]==["core","freestanding-errno"]
        output["selectedErrno"]=report["components"]["freestanding-errno"]
        base=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
              "--sysroot="+str(sdk/"sysroot"),"--sdk-component=freestanding-errno",
              "-nostdinc","-nostdinc++","-ffreestanding","-O0",
              "-I",runtime/"include","-I",runtime]
        objects=[]
        for src in [runtime/name for name in RUNTIME]+[witness]:
            label="compile-"+src.stem
            obj=root/(src.stem+".obj")
            diagnostic=root/(src.stem+".diagnostic.json")
            result=run(label,[*base,"--diagnostic-facts="+str(diagnostic),"-c",src,"-o",obj],"compile")
            if diagnostic.is_file():shutil.copyfile(diagnostic,evidence/diagnostic.name)
            if result.returncode:
                assert not obj.exists(),(src,result.stderr)
                if diagnostic.is_file():assert json.loads(diagnostic.read_text())["accepted"] is False
                return finish("blocked",{"phase":"compile","source":str(src),"rc":result.returncode,
                                         "stderr":result.stderr,"newObjectAbsent":True})
            data=obj.read_bytes()
            assert data[:6]==b"\x7fELF\x02\x01" and int.from_bytes(data[16:18],"little")==1
            output["acceptedObjects"].append({"source":str(src),"objectBytes":len(data)})
            objects.append(obj)
        app=root/"owned-stdio.app";facts=root/"link.json"
        result=run("link",[driver,"--backend=native","--target=linux","--compile-device=cpu",
                            "--sysroot="+str(sdk/"sysroot"),"--sdk-component=freestanding-errno","-ffreestanding",
                            "--linker=cxclinker","--link-facts",facts,*objects,"-o",app],"link")
        if facts.is_file():shutil.copyfile(facts,evidence/facts.name)
        if result.returncode:
            assert not app.exists()
            return finish("blocked",{"phase":"link","rc":result.returncode,"stderr":result.stderr,
                                     "newImageAbsent":True})
        proof=json.loads(facts.read_text())["proof"]
        assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"]
        assert proof["executableBytes"]==app.stat().st_size
        output["link"]=proof
        result=run("target",[app],"target","execve,fcntl,close,openat,read,write,lseek,mmap,munmap,futex")
        if result.returncode!=42:
            return finish("blocked",{"phase":"execution","rc":result.returncode,"stderr":result.stderr})
        assert result.stdout==result.stderr==""
        assert (root/"owned.bin").read_bytes()==b"ABCD"
        output["physicalFileBytes"]="ABCD";output["ambientOutputBytes"]=0
        return finish("accepted-scoped-ordinary-native")


if __name__=="__main__":
    raise SystemExit(main())
