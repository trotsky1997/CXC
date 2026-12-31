#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Direct actual scoped freestanding cstdlib closure; not installed or full Strict."""
import argparse
import json
import os
from pathlib import Path
import re
import shutil
import stat
import subprocess
import tempfile
import time

RUNTIME=("mkdtemp.cpp","alloc.cpp","strto.cpp","host.cpp")


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True)
    p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--strace",default="strace")
    a=p.parse_args()
    driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
    evidence=a.directory.resolve();evidence.mkdir(parents=True,exist_ok=True)
    project=Path(__file__).resolve().parents[2];runtime=project/"sdk/runtime"
    unit=Path(__file__).resolve().parent/"fixtures/native_cstdlib_closure/main.cpp"
    env={**os.environ,"NO_COLOR":"1","LC_ALL":"C"}
    start=time.monotonic();actions=[];objects=[]
    result={"scope":"direct-scoped-ordinary-native-cstdlib","fullNativeStrictSelfBootstrapAccepted":False,
            "installedCstdlibComponent":False,"objects":objects,"actions":actions}
    with tempfile.TemporaryDirectory(prefix="native-cstdlib-",dir=evidence) as tmp:
        root=Path(tmp).resolve();(root/"base").mkdir(mode=0o700)
        def run(label,argv,kind,trace_set="execve"):
            trace=root/(label+".trace");before=time.monotonic()
            q=subprocess.run([a.strace,"-f","-e","trace="+trace_set,"-s","16384","-o",str(trace),
                              *map(str,argv)],cwd=root,env=env,capture_output=True,text=True,timeout=180,umask=0o077)
            raw=trace.read_text();shutil.copyfile(trace,evidence/trace.name)
            for suffix,value in ((".stdout",q.stdout),(".stderr",q.stderr),(".exit",str(q.returncode))):
                (evidence/(label+suffix)).write_text(value)
            assert re.findall(r'execve\("([^"]+)"',raw)==[str(argv[0])],(label,raw)
            actions.append({"step":label,"kind":kind,"rc":q.returncode,"elapsedSeconds":time.monotonic()-before})
            return q,raw
        def finish(status,blocked=None):
            result["status"]=status
            if blocked is not None:result["blockedAt"]=blocked
            result["observedWork"]={k:sum(row["kind"]==k for row in actions) for k in ("inspect","compile","link","target")}
            result["elapsedSeconds"]=time.monotonic()-start
            (evidence/"observation.json").write_text(json.dumps(result,indent=2));print(json.dumps(result))
            return 0 if status=="accepted-scoped-ordinary-native" else 2
        q,_=run("inspect",[driver,"sdk","inspect","--root",sdk,"--target","linux-x64","--json",
                            "--component","freestanding-errno"],"inspect")
        assert q.returncode==0,q.stderr
        selected=json.loads(q.stdout);assert selected["selectedComponents"]==["core","freestanding-errno"]
        result["selectedErrno"]=selected["components"]["freestanding-errno"]
        base=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
              "--sysroot="+str(sdk/"sysroot"),"--sdk-component=freestanding-errno",
              "-ffreestanding","-fno-exceptions","-nostdinc","-nostdinc++","-O0","-I",runtime/"include"]
        products=[]
        for src in [runtime/name for name in RUNTIME]+[unit]:
            label="compile-"+src.stem;obj=root/(src.stem+".obj");diag=root/(src.stem+".diagnostic.json")
            q,_=run(label,[*base,"--diagnostic-facts="+str(diag),"-c",src,"-o",obj],"compile")
            if diag.is_file():shutil.copyfile(diag,evidence/diag.name)
            if q.returncode:
                assert not obj.exists()
                return finish("blocked",{"phase":"compile","source":str(src),"rc":q.returncode,"stderr":q.stderr,
                                         "newObjectAbsent":True})
            data=obj.read_bytes()
            assert data[:6]==b"\x7fELF\x02\x01" and int.from_bytes(data[16:18],"little")==1
            objects.append({"source":str(src),"objectBytes":len(data)});products.append(obj)
        app=root/"owned-cstdlib.app";facts=root/"link.json"
        q,_=run("link",[driver,"--backend=native","--target=linux","--compile-device=cpu",
                         "--sysroot="+str(sdk/"sysroot"),"--sdk-component=freestanding-errno","-ffreestanding",
                         "--linker=cxclinker","--link-facts",facts,*products,"-o",app],"link")
        if facts.is_file():shutil.copyfile(facts,evidence/facts.name)
        if q.returncode:
            assert not app.exists()
            return finish("blocked",{"phase":"link","rc":q.returncode,"stderr":q.stderr,"newImageAbsent":True})
        proof=json.loads(facts.read_text())["proof"]
        assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"] and proof["executableBytes"]==app.stat().st_size
        assert proof["sdkErrnoMembersDecoded"]==proof["sdkErrnoMembersSelected"]==1
        result["link"]=proof
        q,trace=run("target",[app],"target","execve,getrandom,mkdirat,mmap,munmap")
        if q.returncode!=42:return finish("blocked",{"phase":"target","rc":q.returncode,"stderr":q.stderr})
        assert q.stdout==q.stderr==""
        directories=sorted((root/"base").iterdir())
        assert len(directories)==2 and all(path.is_dir() and not path.is_symlink() and
            re.fullmatch(r"owned-[A-Za-z0-9_-]{6}",path.name) and stat.S_IMODE(path.stat().st_mode)==0o700 for path in directories)
        assert not (root/"missing").exists()
        mkdir=[line for line in trace.splitlines() if re.search(r'\bmkdirat\(',line)]
        entropy=[line for line in trace.splitlines() if re.search(r'\bgetrandom\(',line)]
        assert len(mkdir)>=3 and sum("= 0" in line for line in mkdir)==2 and sum("ENOENT" in line for line in mkdir)==1,mkdir
        assert len(entropy)>=3,entropy
        result["actualDirectories"]=[{"name":path.name,"mode":oct(stat.S_IMODE(path.stat().st_mode))} for path in directories]
        result["actualSyscalls"]={"mkdirat":mkdir,"getrandom":entropy}
        result["ambientOutputBytes"]=0
        return finish("accepted-scoped-ordinary-native")


if __name__=="__main__":raise SystemExit(main())
