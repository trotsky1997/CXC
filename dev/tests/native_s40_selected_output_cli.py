#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual selected Native output SDK, no std ABI or full selfhost."""
import argparse,json,os,re,shutil,subprocess,tempfile,time
from pathlib import Path

EXPECTED_OUT=(b"value:-2147483648,4294967295,-9223372036854775808,18446744073709551615\n"
              b"bytes:A\x00B\nbool:1,0\nc-out\n")
EXPECTED_ERR=b"diag:42\nc-err\n"


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True)
    p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--strace",default="strace")
    p.add_argument("--resume-inspects",type=Path,help="Retain the three actual prior inspect receipts; rerun only work whose temporary artifacts were removed.")
    a=p.parse_args();driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
    evidence=a.directory.resolve();evidence.mkdir(parents=True,exist_ok=True)
    unit=Path(__file__).resolve().parent/"fixtures/native_selected_output/main.cpp"
    env={**os.environ,"NO_COLOR":"1","LC_ALL":"C"}
    start=time.monotonic();actions=[];objects=[]
    result={"scope":"selected-scoped-ordinary-native-output","fullNativeStrictSelfBootstrapAccepted":False,
            "installedOutputComponent":True,"objects":objects,"actions":actions}
    with tempfile.TemporaryDirectory(prefix="native-output-",dir=evidence) as tmp:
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
        selections=(("default",[],["core"]),("stdio",["--component","freestanding-stdio"],["core","freestanding-errno","freestanding-stdio"]),
                    ("combined",["--component","freestanding-runtime"],["core","freestanding-errno","freestanding-stdio","freestanding-headers","freestanding-cstdlib","freestanding-output"]))
        for label,flags,expected in selections:
            if a.resume_inspects:
                prior=a.resume_inspects.resolve(strict=True)
                step="inspect-"+label
                for suffix in (".stdout",".stderr",".exit",".trace"):
                    pth=prior/(step+suffix)
                    shutil.copyfile(pth,evidence/pth.name)
                assert int((prior/(step+".exit")).read_text())==0
                trace=(prior/(step+".trace")).read_text()
                assert re.findall(r'execve\("([^"]+)"',trace)==[str(driver)],trace
                # These are prior actual executions, not new observed work.
                result.setdefault("retainedInspectReceipts",[]).append(str(prior/(step+".stdout")))
                report=json.loads((prior/(step+".stdout")).read_text())
            else:
                q,_=run("inspect-"+label,[driver,"sdk","inspect","--root",sdk,"--target","linux-x64","--json",*flags],"inspect")
                assert q.returncode==0,q.stderr
                report=json.loads(q.stdout)
            assert report["selectedComponents"]==expected,(label,report)
            work=report["work"]
            if label!="combined":
                assert "freestanding-output" not in report["components"]
                assert all(work[k]==0 for k in ("outputHeaderFiles","outputHeaderBytes","outputArchiveBytes","outputArchiveMembers"))
            else:
                component=report["components"]["freestanding-output"]
                assert component["kind"]=="native-freestanding-output-runtime" and component["available"]
                assert component["scope"]=="native-explicit-file-output-v1"
                header=Path(component["includePath"])/"cx/native_output.hpp"
                assert header.is_file() and header.is_relative_to(sdk)
                archive=sdk/"sysroot/usr/lib/cxc/freestanding-output/libcxrt-output.a"
                headers=[header,Path(component["includePath"])/"cassert",Path(component["includePath"])/"cx/native_assert.hpp",
                         Path(component["includePath"])/"cx/native_output_api.hpp"]
                assert all(x.is_file() and x.is_relative_to(sdk) for x in headers)
                assert component["headerFiles"]==work["outputHeaderFiles"]==len(headers)==4
                assert component["headerExtentBytes"]==sum(x.stat().st_size for x in headers)
                assert work["outputHeaderBytes"]==0
                assert component["archiveBytes"]==work["outputArchiveBytes"]==archive.stat().st_size
                assert component["archiveMembers"]==work["outputArchiveMembers"]==1
                result["selectedOutput"]=component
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
            assert header in paths and src in paths
            assert all(p==src or p.is_relative_to(sdk) for p in paths),paths
            objects.append({"source":str(src),"objectBytes":len(data),"dependencyFacts":str(evidence/deps.name)});products.append(obj)
        app=root/"owned-output.app";facts=root/"link.json"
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
        result["link"]=proof
        q,trace=run("target",[app],"target","execve,fcntl,dup2,close,openat,read,write,mmap,munmap,futex")
        if q.returncode!=42:return finish("blocked",{"phase":"target","rc":q.returncode,"stderr":q.stderr.decode(errors="replace")})
        assert q.stdout==b"pre-out\npre-c-out\npost-out\n" and q.stderr==b"pre-err\npost-err\n"
        assert (root/"redirect-out.bin").read_bytes()==EXPECTED_OUT
        assert (root/"redirect-err.bin").read_bytes()==EXPECTED_ERR
        assert (root/"untouched.bin").read_bytes()==b""
        dup2=[line for line in trace.splitlines() if re.search(r'\bdup2\(',line)]
        duplicates=[line for line in trace.splitlines() if "F_DUPFD_CLOEXEC" in line]
        writes=[line for line in trace.splitlines() if re.search(r'\bwrite\(',line)]
        assert len(dup2)==4 and len(duplicates)==2,(dup2,duplicates)
        result["actualSyscalls"]={"dup2":dup2,"duplicate":duplicates,"write":writes}
        result["actualOutput"]={"stdout":q.stdout.decode(),"stderr":q.stderr.decode(),
            "redirectedOutBytes":len(EXPECTED_OUT),"redirectedErrBytes":len(EXPECTED_ERR),"untouchedBytes":0}
        for name in ("redirect-out.bin","redirect-err.bin","untouched.bin"):shutil.copyfile(root/name,evidence/name)
        before={p:p.read_bytes() for p in (*products,app,facts)}
        negatives=[]
        for label,src,flags,needle in (
            ("unselected-output",unit,[f if f!="--sdk-component=freestanding-runtime" else "--sdk-component=freestanding-stdio" for f in base],"native_output.hpp"),
            ("unsupported-iostream",unit.with_name("unsupported.cpp"),base,"iostream")):
            bad=root/(label+".obj");diagnostic=root/(label+".diagnostic.json")
            q,_=run(label,[*flags,"--diagnostic-facts="+str(diagnostic),"-c",src,"-o",bad],"compile")
            assert q.returncode!=0 and not bad.exists(),(label,q.returncode,q.stderr)
            assert diagnostic.is_file(),(label,q.stderr)
            shutil.copyfile(diagnostic,evidence/diagnostic.name)
            raw=json.loads(diagnostic.read_text());assert not raw["accepted"] and raw["diagnostics"],raw
            assert needle in src.read_text().splitlines()[1],src
            assert any(str(src)==d.get("location",{}).get("file") and d.get("location",{}).get("line")==2 and "include file not found" in d.get("message","") for d in raw["diagnostics"]),raw
            assert all(p.read_bytes()==v for p,v in before.items())
            negatives.append({"case":label,"diagnostic":raw,"newObjectAbsent":True,"priorUnchanged":True})
        result["negativeControls"]=negatives
        return finish("accepted-scoped-ordinary-native")


if __name__=="__main__":raise SystemExit(main())
