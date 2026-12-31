#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual selected Native platform SDK; no counterfeit POSIX header or Strict selfhost."""
import argparse,json,os,re,shutil,subprocess,tempfile,time
from pathlib import Path

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True)
    p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--strace",default="strace")
    a=p.parse_args();driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
    evidence=a.directory.resolve();evidence.mkdir(parents=True,exist_ok=True)
    user=Path(__file__).resolve().parent/"fixtures/native_selected_platform/main.cpp"
    env={**os.environ,"LC_ALL":"C","NO_COLOR":"1"}
    start=time.monotonic();actions=[];objects=[]
    result={"scope":"selected-scoped-ordinary-native-platform","fullNativeStrictSelfBootstrapAccepted":False,
            "installedPlatformComponent":True,"objects":objects,"actions":actions}
    with tempfile.TemporaryDirectory(prefix="native-platform-",dir=evidence) as tmp:
        root=Path(tmp).resolve()
        def run(label,argv,kind,trace_set="execve"):
            trace=evidence/(label+".trace");before=time.monotonic()
            r=subprocess.run([a.strace,"-f","-e","trace="+trace_set,"-s","8192","-o",str(trace),
                              *map(str,argv)],cwd=root,env=env,stdin=subprocess.DEVNULL,capture_output=True,timeout=180,umask=0o077)
            for suffix,raw in ((".stdout",r.stdout),(".stderr",r.stderr),(".exit",str(r.returncode).encode())):
                (evidence/(label+suffix)).write_bytes(raw)
            raw=trace.read_text()
            actions.append({"step":label,"kind":kind,"rc":r.returncode,"elapsedSeconds":time.monotonic()-before})
            assert re.findall(r'execve\("([^"]+)"',raw)==[str(argv[0])],(label,raw)
            return r,raw
        def finish(status,blocked=None):
            result["status"]=status
            if blocked is not None:result["blockedAt"]=blocked
            result["observedWork"]={k:sum(row["kind"]==k for row in actions) for k in ("inspect","compile","link","target")}
            result["elapsedSeconds"]=time.monotonic()-start
            (evidence/"observation.json").write_text(json.dumps(result,indent=2));print(json.dumps(result))
            return 0 if status=="accepted-scoped-ordinary-native" else 2
        for label,component,expected in (("default",None,["core"]),("stdio","freestanding-stdio",["core","freestanding-errno","freestanding-stdio"]),
            ("combined","freestanding-runtime",["core","freestanding-errno","freestanding-stdio","freestanding-headers","freestanding-cstdlib","freestanding-output","freestanding-string","freestanding-functional","freestanding-vector","freestanding-platform",
                "freestanding-process","freestanding-memory","freestanding-stdexcept","freestanding-worker",
                "freestanding-system-error","freestanding-fs-paths"])):
            argv=[driver,"sdk","inspect","--root",sdk,"--target","linux-x64","--json"]
            if component:argv+=["--component",component]
            q,_=run("inspect-"+label,argv,"inspect")
            assert q.returncode==0,q.stderr
            report=json.loads(q.stdout);assert report["selectedComponents"]==expected
            work=report["work"]
            if label!="combined":
                assert "freestanding-platform" not in report["components"]
                assert all(work[k]==0 for k in ("platformHeaderFiles","platformHeaderBytes","platformArchiveBytes","platformArchiveMembers"))
            else:
                selected=report["components"]["freestanding-platform"]
                assert selected["available"] and selected["kind"]=="native-freestanding-linux-platform-runtime"
                assert selected["scope"]=="native-linux-platform-paths-v13"
                header=Path(selected["includePath"])/"cx/native_platform_linux.hpp"
                archive=Path(selected["archive"])
                assert header.is_file() and header.is_relative_to(sdk) and archive.is_relative_to(sdk)
                physical=header.with_name("native_physical_memory.hpp")
                chrono=Path(selected["includePath"])/"chrono"
                implementation=header.with_name("native_chrono.hpp")
                assert selected["headerFiles"]==work["platformHeaderFiles"]==49
                assert selected["headerExtentBytes"]==sum(p.stat().st_size for p in (
                    header,physical,chrono,implementation,header.with_name("native_linux_io.hpp"),header.with_name("native_spawn_actions.hpp"),
                    header.with_name("native_linux_calendar.hpp"),header.with_name("calendar_civil.hpp"),
                    *(Path(selected["includePath"])/name for name in
                      ("sys/types.h","sys/stat.h","fcntl.h","unistd.h","sys/file.h","sys/mman.h","sys/random.h","sys/wait.h","signal.h","csignal","poll.h","spawn.h","ctime","dirent.h","sys/inotify.h","sys/prctl.h","stdarg.h","stdio.h","stdlib.h","time.h","inttypes.h","pthread.h","sys/time.h","errno.h","sys/socket.h","sys/uio.h","sys/un.h","netinet/in.h","netinet/tcp.h","arpa/inet.h","netdb.h","sched.h","semaphore.h","dlfcn.h","elf.h","sys/user.h","sys/ptrace.h","sys/syscall.h","cx/native_linux_system.hpp","cxc/system.h","cxc/network.h")))) and work["platformHeaderBytes"]==0
                assert selected["archiveBytes"]==work["platformArchiveBytes"]==archive.stat().st_size
                assert selected["archiveMembers"]==work["platformArchiveMembers"]==4
                result["selectedPlatform"]=selected
        base=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
              "--sysroot="+str(sdk/"sysroot"),"--sdk-component=freestanding-runtime","-ffreestanding",
              "-fno-exceptions","-nostdinc","-nostdinc++","-O0"]
        products=[]
        for src in (user,):
            label="compile-"+src.stem;obj=root/(src.stem+".obj")
            diag=evidence/(src.stem+".diagnostic.json");deps=evidence/(src.stem+".dependencies.json")
            q,_=run(label,[*base,"--diagnostic-facts="+str(diag),"--dependency-facts="+str(deps),"-c",src,"-o",obj],"compile")
            if q.returncode:
                assert not obj.exists()
                return finish("blocked",{"phase":"compile","source":str(src),"rc":q.returncode,"stderr":q.stderr.decode(errors="replace"),"newObjectAbsent":True})
            data=obj.read_bytes();assert data[:6]==b"\x7fELF\x02\x01" and int.from_bytes(data[16:18],"little")==1
            dep=json.loads(deps.read_text());assert dep["accepted"] and dep["source"]==str(src) and dep["objectBytes"]==len(data)
            objects.append({"source":str(src),"objectBytes":len(data),"dependencyFacts":str(deps)})
            products.append(obj)
            inputs={Path(row["path"]) for row in dep["inputs"]}
            assert header in inputs and src in inputs
            assert all(path==src or path.is_relative_to(sdk) for path in inputs),inputs
        app=root/"owned-platform.app";facts=evidence/"link.json"
        q,_=run("link",[driver,"--backend=native","--target=linux","--compile-device=cpu","--sysroot="+str(sdk/"sysroot"),
                         "--sdk-component=freestanding-runtime","-ffreestanding","--linker=cxclinker","--link-facts",facts,*products,"-o",app],"link")
        if q.returncode:
            assert not app.exists()
            return finish("blocked",{"phase":"link","rc":q.returncode,"stderr":q.stderr.decode(errors="replace"),"newImageAbsent":True})
        proof=json.loads(facts.read_text())["proof"]
        assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"] and proof["executableBytes"]==app.stat().st_size
        assert proof["sdkPlatformMembersDecoded"]==4 and proof["sdkPlatformMembersSelected"]==1
        result["link"]=proof
        (root/"linked-app").symlink_to(app)
        (root/"not-executable").write_bytes(b"task-owned non-executable\n");(root/"not-executable").chmod(0o600)
        (root/"capture-dir").mkdir(mode=0o700)
        q,trace=run("target",[app],"target","execve,readlinkat,newfstatat,access,openat,fcntl,close,unlinkat,read,write,lseek")
        if q.returncode!=42:return finish("blocked",{"phase":"target","rc":q.returncode,"stderr":q.stderr.decode(errors="replace")})
        assert q.stdout==q.stderr==b"" and not (root/"capture-dir").exists()
        assert (root/"not-executable").read_bytes()==b"task-owned non-executable\n"
        rows={name:[ln for ln in trace.splitlines() if re.search(r"\b"+name+r"\(",ln)] for name in
              ("readlinkat","newfstatat","access","openat","fcntl","close","unlinkat","read","write","lseek")}
        assert len([ln for ln in rows["readlinkat"] if '"/proc/self/exe"' in ln])==1
        capture_opens=[ln for ln in rows["openat"] if '"capture-dir/capture.bin"' in ln]
        assert len(capture_opens)==2 and any("= 0" in ln and "O_EXCL" in ln and "O_CLOEXEC" in ln and "0600" in ln for ln in capture_opens)
        assert any("EEXIST" in ln for ln in capture_opens)
        assert len([ln for ln in rows["fcntl"] if "F_DUPFD_CLOEXEC" in ln])==1
        assert len([ln for ln in rows["unlinkat"] if '"capture-dir' in ln])==4
        assert any("ENOTEMPTY" in ln for ln in rows["unlinkat"]) and any("ENOENT" in ln for ln in rows["unlinkat"])
        assert any("EACCES" in ln and '"not-executable"' in ln for ln in rows["access"])
        assert any('"linked-app"' in ln and "= 0" in ln for ln in rows["access"])
        assert not any('"x"' in ln or '"xy"' in ln for ln in rows["openat"]+rows["unlinkat"])
        result["actualSyscalls"]=rows
        result["actualOutput"]={"stdoutBytes":0,"stderrBytes":0,"captureDirectoryRemoved":True,
                                "nonExecutableInputUnchanged":True}
        before={p:p.read_bytes() for p in (*products,app,facts)}
        negatives=[]
        for label,src,flags in (
            ("unselected-platform",user,[f if f!="--sdk-component=freestanding-runtime" else "--sdk-component=freestanding-stdio" for f in base]),
            ("unsupported-fcntl",user.with_name("unsupported.cpp"),base)):
            bad=root/(label+".obj");diag=evidence/(label+".diagnostic.json")
            rejected,_=run(label,[*flags,"--diagnostic-facts="+str(diag),"-c",src,"-o",bad],"compile")
            assert rejected.returncode!=0 and not bad.exists(),(label,rejected.stderr)
            actual=json.loads(diag.read_text());assert not actual["accepted"] and actual["diagnostics"]
            assert any(d.get("stage")=="preprocess" and d.get("message")=="include file not found" and
                       d.get("location",{}).get("file")==str(src) and d.get("location",{}).get("line")==2
                       for d in actual["diagnostics"]),actual
            assert all(p.read_bytes()==v for p,v in before.items())
            negatives.append({"label":label,"diagnostic":actual,"newObjectAbsent":True,"priorUnchanged":True})
        result["negativeControls"]=negatives
        return finish("accepted-scoped-ordinary-native")
if __name__=="__main__":raise SystemExit(main())
