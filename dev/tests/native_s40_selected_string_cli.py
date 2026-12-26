#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual selected char-string SDK package smoke; no general std string or selfhost."""
import argparse,json,os,re,shutil,subprocess,tempfile,time
from pathlib import Path

EXPECTED_OUT=b"/tmp/cxc-json-XXXXXX/facts.jsonl\n"


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True)
    p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--strace",default="strace")
    a=p.parse_args();driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
    evidence=a.directory.resolve();evidence.mkdir(parents=True,exist_ok=True)
    unit=Path(__file__).resolve().parent/"fixtures/native_selected_string/platform_path.cpp"
    env={**os.environ,"NO_COLOR":"1","LC_ALL":"C"}
    start=time.monotonic();actions=[];objects=[]
    result={"scope":"selected-scoped-ordinary-native-char-string","fullNativeStrictSelfBootstrapAccepted":False,
            "installedStringComponent":True,"objects":objects,"actions":actions}
    with tempfile.TemporaryDirectory(prefix="native-string-",dir=evidence) as tmp:
        root=Path(tmp).resolve()
        def run(label,argv,kind,trace_set="execve"):
            trace=root/(label+".trace");before=time.monotonic()
            r=subprocess.run([a.strace,"-f","-e","trace="+trace_set,"-s","16384","-o",str(trace),
                              *map(str,argv)],cwd=root,env=env,capture_output=True,timeout=180,umask=0o077)
            raw=trace.read_text();shutil.copyfile(trace,evidence/trace.name)
            for suffix,value in ((".stdout",r.stdout),(".stderr",r.stderr),(".exit",str(r.returncode).encode())):
                (evidence/(label+suffix)).write_bytes(value)
            assert re.findall(r'execve\("([^"]+)"',raw)==[str(argv[0])],(label,raw)
            actions.append({"step":label,"kind":kind,"rc":r.returncode,"elapsedSeconds":time.monotonic()-before})
            return r,raw
        def finish(status,blocked=None):
            result["status"]=status
            if blocked is not None:result["blockedAt"]=blocked
            result["observedWork"]={k:sum(row["kind"]==k for row in actions) for k in ("inspect","compile","link","target")}
            result["elapsedSeconds"]=time.monotonic()-start
            (evidence/"observation.json").write_text(json.dumps(result,indent=2));print(json.dumps(result))
            return 0 if status=="accepted-scoped-ordinary-native" else 2
        selections=(("default",[],["core"]),("headers",["--component","freestanding-headers"],["core","freestanding-headers"]),
                    ("combined",["--component","freestanding-runtime"],["core","freestanding-errno","freestanding-stdio","freestanding-headers","freestanding-cstdlib","freestanding-output","freestanding-string"]))
        names=("string","cx/string.hpp","cx/native_char_string.hpp","cx/owned_char_storage.hpp","cx/char_traits_core.hpp","cx/base64_bytes_core.hpp")
        for label,flags,expected in selections:
            q,_=run("inspect-"+label,[driver,"sdk","inspect","--root",sdk,"--target","linux-x64","--json",*flags],"inspect")
            assert q.returncode==0,q.stderr
            report=json.loads(q.stdout)
            assert report["selectedComponents"]==expected,(label,report)
            work=report["work"]
            if label!="combined":
                assert "freestanding-string" not in report["components"]
                assert work["stringHeaderFiles"]==work["stringHeaderBytes"]==0
            else:
                component=report["components"]["freestanding-string"]
                assert component["kind"]=="native-freestanding-char-string-headers" and component["available"]
                assert component["scope"]=="native-owned-char-string-v1" and "archive" not in component
                include=Path(component["includePath"])
                headers={include/name for name in names}
                assert all(p.is_file() and p.is_relative_to(sdk) for p in headers)
                assert component["headerFiles"]==work["stringHeaderFiles"]==len(names)
                assert component["headerExtentBytes"]==sum(p.stat().st_size for p in headers)
                assert work["stringHeaderBytes"]==0
                result["selectedString"]=component
        base=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
              "--sysroot="+str(sdk/"sysroot"),"--sdk-component=freestanding-runtime",
              "-ffreestanding","-fno-exceptions","-nostdinc","-nostdinc++","-O0"]
        products=[]
        for src in (unit,):
            label="compile-"+src.stem;obj=root/(src.stem+".obj");diag=root/(src.stem+".diagnostic.json")
            deps=root/(src.stem+".dependencies.json")
            q,_=run(label,[*base,"--diagnostic-facts="+str(diag),"--dependency-facts="+str(deps),"-c",src,"-o",obj],"compile")
            if diag.is_file():shutil.copyfile(diag,evidence/diag.name)
            if deps.is_file():shutil.copyfile(deps,evidence/deps.name)
            if q.returncode:
                assert not obj.exists()
                return finish("blocked",{"phase":"compile","source":str(src),"rc":q.returncode,"stderr":q.stderr.decode(errors="replace"),
                                         "newObjectAbsent":True})
            data=obj.read_bytes()
            assert data[:6]==b"\x7fELF\x02\x01" and int.from_bytes(data[16:18],"little")==1
            dependency=json.loads(deps.read_text())
            assert dependency["accepted"] and dependency["objectBytes"]==len(data) and dependency["source"]==str(src)
            paths={Path(x["path"]) for x in dependency["inputs"]}
            assert headers<=paths and src in paths,(headers-paths,paths)
            assert all(p==src or p.is_relative_to(sdk) for p in paths),paths
            objects.append({"source":str(src),"objectBytes":len(data),"dependencyFacts":str(evidence/deps.name)});products.append(obj)
        app=root/"owned-path.app";facts=root/"link.json"
        q,_=run("link",[driver,"--backend=native","--target=linux","--compile-device=cpu",
                         "--sysroot="+str(sdk/"sysroot"),"--sdk-component=freestanding-runtime","-ffreestanding",
                         "--linker=cxclinker","--link-facts",facts,*products,"-o",app],"link")
        if facts.is_file():shutil.copyfile(facts,evidence/facts.name)
        if q.returncode:
            assert not app.exists()
            return finish("blocked",{"phase":"link","rc":q.returncode,"stderr":q.stderr.decode(errors="replace"),"newImageAbsent":True})
        proof=json.loads(facts.read_text())["proof"]
        assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"] and proof["executableBytes"]==app.stat().st_size
        assert proof["sdkOutputMembersDecoded"]==proof["sdkOutputMembersSelected"]==1
        assert proof["sdkCstdlibMembersDecoded"]==3 and proof["sdkCstdlibMembersSelected"]>0
        result["link"]=proof
        q,trace=run("target",[app],"target","execve,write,mmap,munmap")
        if q.returncode!=42:return finish("blocked",{"phase":"target","rc":q.returncode,"stderr":q.stderr.decode(errors="replace")})
        assert q.stdout==EXPECTED_OUT and q.stderr==b"",q
        result["actualOutput"]={"stdout":q.stdout.decode(),"stderrBytes":0}
        result["actualSyscalls"]={k:[ln for ln in trace.splitlines() if re.search(r"\b"+k+r"\(",ln)] for k in ("write","mmap","munmap")}
        before={p:p.read_bytes() for p in (*products,app,facts)}
        negatives=[]
        for label,src,flags in (
            ("unselected-string",unit,[f if f!="--sdk-component=freestanding-runtime" else "--sdk-component=freestanding-headers" for f in base]),
            ("unsupported-generic",unit.with_name("unsupported.cpp"),base)):
            bad=root/(label+".obj");diagnostic=root/(label+".diagnostic.json")
            q,_=run(label,[*flags,"--diagnostic-facts="+str(diagnostic),"-c",src,"-o",bad],"compile")
            assert q.returncode!=0 and not bad.exists(),(label,q.returncode,q.stderr)
            assert diagnostic.is_file(),(label,q.stderr)
            shutil.copyfile(diagnostic,evidence/diagnostic.name)
            raw=json.loads(diagnostic.read_text());assert not raw["accepted"] and raw["diagnostics"],raw
            if label=="unselected-string":
                assert any(str(src)==d.get("location",{}).get("file") and d.get("location",{}).get("line")==2 and "include file not found" in d.get("message","") for d in raw["diagnostics"]),raw
            assert all(p.read_bytes()==v for p,v in before.items())
            negatives.append({"case":label,"diagnostic":raw,"newObjectAbsent":True,"priorUnchanged":True})
        result["negativeControls"]=negatives
        return finish("accepted-scoped-ordinary-native")


if __name__=="__main__":raise SystemExit(main())
