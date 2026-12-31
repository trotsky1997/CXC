#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual current Native platform provider; no counterfeit POSIX header or Strict selfhost."""
import argparse,json,os,re,shutil,subprocess,tempfile,time
from pathlib import Path

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True)
    p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--strace",default="strace")
    a=p.parse_args();driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
    evidence=a.directory.resolve();evidence.mkdir(parents=True,exist_ok=True)
    repo=Path(__file__).resolve().parents[2]
    provider=repo/"sdk/runtime/native_platform_linux.cpp"
    user=Path(__file__).resolve().parent/"fixtures/native_platform_scope/main.cpp"
    env={**os.environ,"LC_ALL":"C","NO_COLOR":"1"}
    start=time.monotonic();actions=[];objects=[]
    result={"scope":"direct-scoped-ordinary-native-platform","fullNativeStrictSelfBootstrapAccepted":False,
            "installedPlatformComponent":False,"objects":objects,"actions":actions}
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
        q,_=run("inspect",[driver,"sdk","inspect","--root",sdk,"--target","linux-x64","--json","--component","freestanding-runtime"],"inspect")
        assert q.returncode==0,q.stderr
        report=json.loads(q.stdout);assert "freestanding-cstdlib" in report["selectedComponents"] and "freestanding-vector" in report["selectedComponents"]
        base=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
              "--sysroot="+str(sdk/"sysroot"),"--sdk-component=freestanding-runtime","-ffreestanding",
              "-fno-exceptions","-nostdinc","-nostdinc++","-O0"]
        products=[]
        for src in (provider,user):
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
            if src==provider:
                shutil.copyfile(obj,evidence/"native_platform_linux.obj")
                physical=subprocess.run(["readelf","-W","-h","-S","-s","-g","-r",str(obj)],cwd=root,env=env,capture_output=True,timeout=15)
                (evidence/"provider.elf.txt").write_bytes(physical.stdout)
                assert physical.returncode==0,physical.stderr
        app=root/"owned-platform.app";facts=evidence/"link.json"
        q,_=run("link",[driver,"--backend=native","--target=linux","--compile-device=cpu","--sysroot="+str(sdk/"sysroot"),
                         "--sdk-component=freestanding-runtime","-ffreestanding","--linker=cxclinker","--link-facts",facts,*products,"-o",app],"link")
        if q.returncode:
            assert not app.exists()
            return finish("blocked",{"phase":"link","rc":q.returncode,"stderr":q.stderr.decode(errors="replace"),"newImageAbsent":True})
        proof=json.loads(facts.read_text())["proof"]
        assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"] and proof["executableBytes"]==app.stat().st_size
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
        return finish("accepted-scoped-ordinary-native")
if __name__=="__main__":raise SystemExit(main())
