#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual combined installed cstdlib and one shared allocator; not full std."""
import argparse,json,os,re,shutil,stat,subprocess,tempfile,time
from pathlib import Path


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",required=True,type=Path)
    p.add_argument("--directory",required=True,type=Path)
    p.add_argument("--strace",default="strace")
    a=p.parse_args();driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
    evidence=a.directory.resolve();evidence.mkdir(parents=True,exist_ok=True)
    fixture=Path(__file__).resolve().parent/"fixtures/native_selected_cstdlib"
    env={**os.environ,"NO_COLOR":"1","LC_ALL":"C"}
    start=time.monotonic();actions=[]
    with tempfile.TemporaryDirectory(prefix="selected-cstdlib-",dir=evidence) as tmp:
        work=Path(tmp).resolve();(work/"base").mkdir(mode=0o700)
        def run(label,argv,kind,expected,trace_set="execve"):
            trace=work/(label+".trace");before=time.monotonic()
            r=subprocess.run([a.strace,"-f","-e","trace="+trace_set,"-s","16384","-o",str(trace),
                              *map(str,argv)],cwd=work,env=env,capture_output=True,text=True,timeout=180,umask=0o077)
            raw=trace.read_text();shutil.copyfile(trace,evidence/trace.name)
            for suffix,value in ((".stdout",r.stdout),(".stderr",r.stderr),(".exit",str(r.returncode))):
                (evidence/(label+suffix)).write_text(value)
            assert r.returncode==expected,(label,r)
            assert re.findall(r'execve\("([^"]+)"',raw)==[str(argv[0])],(label,raw)
            actions.append({"step":label,"kind":kind,"rc":r.returncode,"elapsedSeconds":time.monotonic()-before})
            return r,raw
        inspect=[driver,"sdk","inspect","--root",sdk,"--target","linux-x64","--json"]
        default=json.loads(run("default",inspect,"inspect",0)[0].stdout)
        subset=json.loads(run("stdio-subset",[*inspect,"--component","freestanding-stdio"],"inspect",0)[0].stdout)
        assert default["selectedComponents"]==["core"]
        assert subset["selectedComponents"]==["core","freestanding-errno","freestanding-stdio"]
        for unselected in (default,subset):
            assert "freestanding-cstdlib" not in unselected["components"]
            assert all(unselected["work"][k]==0 for k in ("cstdlibHeaderFiles","cstdlibHeaderBytes","cstdlibArchiveBytes","cstdlibArchiveMembers"))
        selected=json.loads(run("combined",[*inspect,"--component","freestanding-runtime"],"inspect",0)[0].stdout)
        assert selected["selectedComponents"]==["core","freestanding-errno","freestanding-stdio","freestanding-headers","freestanding-cstdlib"]
        component=selected["components"]["freestanding-cstdlib"]
        includes=Path(component["includePath"]);archive=Path(component["archive"])
        assert component["scope"]=="native-bounded-cstdlib-v1" and component["headerFiles"]==2 and component["archiveMembers"]==3
        assert component["headerExtentBytes"]==sum((includes/name).stat().st_size for name in ("cstdlib","cx/freestanding_cstdlib.hpp"))
        assert archive.stat().st_size==component["archiveBytes"] and selected["work"]["cstdlibHeaderBytes"]==0
        base=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
              "--sysroot="+str(sdk/"sysroot"),"-nostdinc","-nostdinc++","-ffreestanding","-O0"]
        flags=[*base,"--sdk-component=freestanding-runtime"]
        obj=work/"main.obj";app=work/"main.app";deps=work/"dependencies.json";facts=work/"link.json"
        run("compile",[*flags,"--dependency-facts="+str(deps),"-c",fixture/"main.cpp","-o",obj],"compile",0)
        dep=json.loads(deps.read_text());shutil.copyfile(deps,evidence/deps.name)
        paths={Path(row["path"]).resolve() for row in dep["inputs"]}
        errno_include=Path(selected["components"]["freestanding-errno"]["includePath"])
        expected={fixture/"main.cpp",includes/"cstdlib",includes/"cx/freestanding_cstdlib.hpp",
                  errno_include/"cerrno",errno_include/"cx/cerrno.hpp",errno_include/"cx/errno.hpp"}
        assert expected.issubset(paths) and all(path==fixture/"main.cpp" or path.is_relative_to(sdk/"sysroot") for path in paths),paths
        run("link",[*flags,"--linker=cxclinker","--link-facts",facts,obj,"-o",app],"link",0)
        proof=json.loads(facts.read_text())["proof"];shutil.copyfile(facts,evidence/facts.name)
        assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"] and proof["executableBytes"]==app.stat().st_size
        assert proof["sdkCstdlibArchive"]==str(archive) and proof["sdkCstdlibMembersDecoded"]==proof["sdkCstdlibMembersSelected"]==3
        assert proof["sdkStdioArchive"]==selected["components"]["freestanding-stdio"]["archive"]
        # Combined profile supplies exactly one shared host allocator from
        # the ten-member stdio archive; no duplicate host provider.
        assert proof["sdkStdioMembersDecoded"]==10 and proof["sdkStdioMembersSelected"]==1
        assert proof["sdkErrnoMembersDecoded"]==proof["sdkErrnoMembersSelected"]==1
        target,trace=run("target",[app],"target",42,"execve,getrandom,mkdirat,mmap,munmap")
        assert target.stdout==target.stderr==""
        directories=sorted((work/"base").iterdir())
        assert len(directories)==2 and all(path.is_dir() and not path.is_symlink() and
            re.fullmatch(r"owned-[A-Za-z0-9_-]{6}",path.name) and stat.S_IMODE(path.stat().st_mode)==0o700 for path in directories)
        assert not (work/"missing").exists()
        mkdir=[line for line in trace.splitlines() if re.search(r'\bmkdirat\(',line)]
        entropy=[line for line in trace.splitlines() if re.search(r'\bgetrandom\(',line)]
        assert len(mkdir)>=3 and sum("= 0" in line for line in mkdir)==2 and sum("ENOENT" in line for line in mkdir)==1,mkdir
        assert len(entropy)>=3
        prior=obj.read_bytes(),app.read_bytes()
        negatives={}
        for label,arguments,src in (("unselected",[*base,"--sdk-component=freestanding-stdio"],fixture/"main.cpp"),
                                    ("unsupported",flags,fixture/"unsupported.cpp")):
            refused=work/(label+".obj");diag=work/(label+".diagnostic.json")
            run(label,[*arguments,"--diagnostic-facts="+str(diag),"-c",src,"-o",refused],"compile",1)
            assert not refused.exists() and (obj.read_bytes(),app.read_bytes())==prior
            diagnostic=json.loads(diag.read_text());shutil.copyfile(diag,evidence/diag.name)
            assert diagnostic["accepted"] is False and diagnostic["diagnosticCount"]>0
            if label=="unselected":assert any(row["stage"]=="preprocess" and row["message"]=="include file not found" for row in diagnostic["diagnostics"])
            else:assert any(row["stage"]=="semantic" and "undeclared" in row["message"] for row in diagnostic["diagnostics"])
            negatives[label]={"diagnostics":diagnostic,"newObjectAbsent":True,"priorProductsUnchanged":True}
        out={"scope":"combined-selected-ordinary-native-cstdlib","fullNativeStrictSelfBootstrapAccepted":False,
             "selected":component,"defaultOptionalWork":{k:default["work"][k] for k in ("cstdlibHeaderFiles","cstdlibHeaderBytes","cstdlibArchiveBytes","cstdlibArchiveMembers")},
             "stdioSubsetOptionalWork":{k:subset["work"][k] for k in ("cstdlibHeaderFiles","cstdlibHeaderBytes","cstdlibArchiveBytes","cstdlibArchiveMembers")},
             "objectBytes":obj.stat().st_size,"executableBytes":app.stat().st_size,"dependencies":sorted(map(str,paths)),
             "link":proof,"actualDirectories":[{"name":x.name,"mode":oct(stat.S_IMODE(x.stat().st_mode))} for x in directories],
             "actualSyscalls":{"mkdirat":mkdir,"getrandom":entropy},"ambientOutputBytes":0,"negative":negatives,
             "observedWork":{k:sum(row["kind"]==k for row in actions) for k in ("inspect","compile","link","target")},
             "actions":actions,"elapsedSeconds":time.monotonic()-start}
        (evidence/"observation.json").write_text(json.dumps(out,indent=2));print(json.dumps(out))


if __name__=="__main__":main()
