#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual selected installed scoped stdio+errno, not complete standard library."""
import argparse
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import time

HEADERS=("cstdio","cx/stdio.hpp","cx/stdio_text.hpp","cx/stdio_position.hpp","cx/mbstate.hpp",
         "cx/error_text.hpp","cx/error_string_buffer.hpp")


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",required=True,type=Path)
    p.add_argument("--directory",required=True,type=Path)
    p.add_argument("--strace",default="strace")
    p.add_argument("--resume-positive",type=Path,help="validate five prior raw successful actions; run only missing negatives")
    a=p.parse_args()
    driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
    evidence=a.directory.resolve();evidence.mkdir(parents=True,exist_ok=True)
    fixture=Path(__file__).resolve().parent/"fixtures/native_selected_stdio"
    env={**os.environ,"NO_COLOR":"1","LC_ALL":"C"}
    start=time.monotonic();actions=[]
    with tempfile.TemporaryDirectory(prefix="selected-stdio-",dir=evidence) as tmp:
        work=Path(tmp).resolve()
        def run(label,argv,kind,expected,trace_set="execve"):
            trace=work/(label+".trace");before=time.monotonic()
            r=subprocess.run([a.strace,"-f","-e","trace="+trace_set,"-s","16384","-o",str(trace),
                              *map(str,argv)],cwd=work,env=env,capture_output=True,text=True,timeout=180)
            raw=trace.read_text();shutil.copyfile(trace,evidence/trace.name)
            for suffix,value in ((".stdout",r.stdout),(".stderr",r.stderr),(".exit",str(r.returncode))):
                (evidence/(label+suffix)).write_text(value)
            assert r.returncode==expected,(label,r)
            assert re.findall(r'execve\("([^"]+)"',raw)==[str(argv[0])],(label,raw)
            actions.append({"step":label,"kind":kind,"rc":r.returncode,"elapsedSeconds":time.monotonic()-before})
            return r
        saved=a.resume_positive.resolve() if a.resume_positive else None
        def replay(label,kind,exe,expected,required=()):
            assert saved
            raw=(saved/(label+".trace")).read_text()
            assert re.findall(r'execve\("([^"]+)"',raw)==[str(exe)],(label,raw)
            assert all(str(token) in raw for token in required),(label,raw)
            assert int((saved/(label+".exit")).read_text())==expected
            out=(saved/(label+".stdout")).read_text()
            err=(saved/(label+".stderr")).read_text()
            for suffix in (".trace",".stdout",".stderr",".exit"):
                original=saved/(label+suffix)
                if original.parent!=evidence:shutil.copyfile(original,evidence/original.name)
            actions.append({"step":label,"kind":kind,"rc":expected,"resumedRawReceipt":True})
            return out,err,raw
        inspect=[driver,"sdk","inspect","--root",sdk,"--target","linux-x64","--json"]
        default=json.loads(replay("default","inspect",driver,0,("sdk","inspect",str(sdk)))[0] if saved else run("default",inspect,"inspect",0).stdout)
        assert default["selectedComponents"]==["core"]
        assert all(default["work"][k]==0 for k in ("stdioHeaderFiles","stdioHeaderBytes","stdioArchiveBytes","stdioArchiveMembers","errnoHeaderFiles","errnoArchiveBytes","freestandingHeaderFiles","freestandingHeaderBytes"))
        assert not any(name in default["components"] for name in ("freestanding-stdio","freestanding-errno","freestanding-headers"))
        selected=json.loads(replay("selected","inspect",driver,0,("sdk","inspect",str(sdk),"freestanding-stdio"))[0] if saved else run("selected",[*inspect,"--component","freestanding-stdio"],"inspect",0).stdout)
        assert selected["selectedComponents"]==["core","freestanding-errno","freestanding-stdio"]
        component=selected["components"]["freestanding-stdio"]
        includes=Path(component["includePath"]);archive=Path(component["archive"])
        assert component["headerFiles"]==len(HEADERS) and component["archiveMembers"]==10
        assert component["headerExtentBytes"]==sum((includes/name).stat().st_size for name in HEADERS)
        assert archive.stat().st_size==component["archiveBytes"]
        assert selected["work"]["stdioHeaderBytes"]==0 and selected["work"]["stdioArchiveBytes"]==archive.stat().st_size
        assert selected["work"]["freestandingHeaderFiles"]==selected["work"]["freestandingHeaderBytes"]==0
        base=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
              "--sysroot="+str(sdk/"sysroot"),"-nostdinc","-nostdinc++","-ffreestanding","-O0"]
        flags=[*base,"--sdk-component=freestanding-stdio"]
        obj=work/"main.obj";app=work/"main.app";deps=work/"dependencies.json";facts=work/"link.json"
        if saved:
            d=json.loads((saved/"dependencies.json").read_text())
            assert d["accepted"] is True and d["source"]==str(fixture/"main.cpp") and d["objectBytes"]>0
            replay("compile","compile",driver,0,("-c",str(fixture/"main.cpp"),d["object"],"--sdk-component=freestanding-stdio","-ffreestanding"))
            if saved!=evidence:shutil.copyfile(saved/"dependencies.json",evidence/deps.name)
        else:
            run("compile",[*flags,"--dependency-facts="+str(deps),"-c",fixture/"main.cpp","-o",obj],"compile",0)
            d=json.loads(deps.read_text());shutil.copyfile(deps,evidence/deps.name)
            assert d["objectBytes"]==obj.stat().st_size
        paths={Path(item["path"]).resolve() for item in d["inputs"]}
        expected={fixture/"main.cpp",*(includes/name for name in HEADERS)}
        errno_include=Path(selected["components"]["freestanding-errno"]["includePath"])
        expected.update(errno_include/name for name in ("cerrno","cx/cerrno.hpp","cx/errno.hpp"))
        assert expected.issubset(paths),(expected,paths)
        assert all(path==fixture/"main.cpp" or path.is_relative_to(sdk/"sysroot") for path in paths),paths
        if saved:
            proof=json.loads((saved/"link.json").read_text())["proof"]
            old_app=Path(d["object"]).with_name("main.app")
            replay("link","link",driver,0,("--linker=cxclinker",d["object"],str(old_app),"--sdk-component=freestanding-stdio"))
            if saved!=evidence:shutil.copyfile(saved/"link.json",evidence/facts.name)
        else:
            run("link",[*flags,"--linker=cxclinker","--link-facts",facts,obj,"-o",app],"link",0)
            proof=json.loads(facts.read_text())["proof"];shutil.copyfile(facts,evidence/facts.name)
        assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"]
        assert proof["sdkStdioArchive"]==str(archive) and proof["sdkStdioMembersDecoded"]==10
        assert proof["sdkStdioMembersSelected"]>0 and proof["sdkErrnoMembersDecoded"]==proof["sdkErrnoMembersSelected"]==1
        assert proof["runtimeTlsStartup"] is True and proof["executableBytes"]>0
        if saved:
            target_out,target_err,target_trace=replay("target","target",old_app,42)
            # Original gate checked physical file before the observer stopped.
            # The actual retained target read provides independent byte
            # evidence; the old temporary object/image/file was then removed.
            assert re.search(r'read\(\d+, "ABCD", 5\)\s+= 4',target_trace),target_trace
            object_bytes=d["objectBytes"];image_bytes=proof["executableBytes"];prior=None
        else:
            assert proof["executableBytes"]==app.stat().st_size
            target=run("target",[app],"target",42,"execve,fcntl,close,openat,read,write,lseek,mmap,munmap,futex")
            target_out,target_err=target.stdout,target.stderr
            assert (work/"selected.bin").read_bytes()==b"ABCD"
            object_bytes=obj.stat().st_size;image_bytes=app.stat().st_size
            prior=obj.read_bytes(),app.read_bytes()
        assert target_out=="" and target_err=="owned: Bad file descriptor\n"
        # Default unselected C++ route has no freestanding selector, so
        # test actual absent header in normal Native mode, not flag refusal.
        unselected_base=[arg for arg in base if arg!="-ffreestanding"]
        for label,arguments,src in (("unselected",unselected_base,fixture/"main.cpp"),("unsupported",flags,fixture/"unsupported.cpp")):
            refused=work/(label+".obj");diag=work/(label+".diagnostic.json")
            result=run(label,[*arguments,"--diagnostic-facts="+str(diag),"-c",src,"-o",refused],"compile",1)
            assert not refused.exists()
            if prior is not None:assert (obj.read_bytes(),app.read_bytes())==prior
            assert diag.is_file()
            diagnostic=json.loads(diag.read_text());shutil.copyfile(diag,evidence/diag.name)
            assert diagnostic["accepted"] is False and diagnostic["diagnosticCount"]>0
            if label=="unselected":
                assert any(row["stage"]=="preprocess" and row["message"]=="include file not found" for row in diagnostic["diagnostics"])
            else:
                assert any(row["stage"]=="semantic" and "undeclared" in row["message"] for row in diagnostic["diagnostics"])
        result={"scope":"selected-ordinary-native-scoped-stdio","fullNativeStrictSelfBootstrapAccepted":False,
                "selected":component,"defaultOptionalWork":{k:default["work"][k] for k in ("stdioHeaderFiles","stdioHeaderBytes","stdioArchiveBytes","stdioArchiveMembers","freestandingHeaderFiles","freestandingHeaderBytes")},
                "objectBytes":object_bytes,"executableBytes":image_bytes,"dependencies":sorted(map(str,paths)),
                "link":proof,"actualFileBytes":"ABCD","stdoutBytes":0,"explicitStderr":target_err,
                "resumedPositiveReceipt":bool(saved),"priorProductBytesComparedInSameSession":prior is not None,
                "observedWork":{k:sum(row["kind"]==k for row in actions) for k in ("inspect","compile","link","target")},
                "actions":actions,"elapsedSeconds":time.monotonic()-start}
        (evidence/"observation.json").write_text(json.dumps(result,indent=2))
        print(json.dumps(result))


if __name__=="__main__":main()
