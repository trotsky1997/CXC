#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual bounded counted Native filesystem path provider direct scope."""
import argparse,collections,json,os,re,subprocess,tempfile,time
from pathlib import Path
def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("--compiler",type=Path,required=True);p.add_argument("--directory",type=Path,required=True);p.add_argument("--strace",default="strace")
    p.add_argument("--resume-from",type=Path);p.add_argument("--installed",action="store_true")
    a=p.parse_args();driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent;out=a.directory.resolve()
    out.mkdir(parents=True,exist_ok=False);repo=Path(__file__).resolve().parents[2]
    env={**os.environ,"LC_ALL":"C","NO_COLOR":"1"};start=time.monotonic_ns();actions=[];objects=[]
    assert not(a.installed and a.resume_from)
    result={"scope":"installed-scoped-ordinary-native-counted-filesystem-paths" if a.installed else "direct-scoped-ordinary-native-counted-filesystem-paths","actions":actions,"objects":objects,"fullNativeStrictSelfBootstrapAccepted":False}
    def save(status,blocked=None):
        result["status"]=status;result["elapsedNs"]=time.monotonic_ns()-start
        if blocked:result["blockedAt"]=blocked
        (out/"observation.json").write_text(json.dumps(result,indent=2));print(json.dumps(result))
        return 0 if status=="accepted" else 2
    with tempfile.TemporaryDirectory(prefix="owned-paths-",dir=repo.parent/"work") as tmp:
        root=Path(tmp).resolve()
        def run(label,argv,kind,calls="execve"):
            trace=out/(label+".trace");t=time.monotonic_ns()
            q=subprocess.run([a.strace,"-f","-qq","-e","trace="+calls,"-s","8192","-o",str(trace),*map(str,argv)],cwd=root,env=env,stdin=subprocess.DEVNULL,capture_output=True,timeout=90,umask=0o077)
            for suffix,raw in ((".stdout",q.stdout),(".stderr",q.stderr),(".exit",str(q.returncode).encode())):(out/(label+suffix)).write_bytes(raw)
            raw=trace.read_text();actions.append({"label":label,"kind":kind,"rc":q.returncode,"elapsedNs":time.monotonic_ns()-t})
            (out/"actions.json").write_text(json.dumps(actions,indent=2))
            assert re.findall(r'execve\("([^"]+)"',raw)==[str(argv[0])],(label,raw)
            return q,raw
        if a.resume_from:
            prior=a.resume_from.resolve(strict=True)
            retained=json.loads((prior/"actions.json").read_text())
            assert [(x["label"],x["rc"]) for x in retained]==[("inspect",0),("paths-compile",0),("canonical-compile",0),("consumer-compile",0),("link",0)]
            app=(prior/"paths.app").resolve(strict=True)
            proof=json.loads((prior/"link.json").read_text())["proof"]
            assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"] and proof["executableBytes"]==app.stat().st_size
            for label,src in (("paths",repo/"sdk/runtime/filesystem.cpp"),("canonical",repo/"sdk/runtime/filesystem_links.cpp"),("consumer",repo/"dev/tests/fixtures/native_counted_fs_paths/main.cpp")):
                dep=json.loads((prior/(label+".dependencies.json")).read_text());obj=prior/(label+".obj")
                assert dep["accepted"] and dep["source"]==str(src) and obj.stat().st_size==dep["objectBytes"]
                objects.append({"source":str(src),"objectBytes":dep["objectBytes"],"inputBytes":dep["inputBytes"],"inputIdentities":dep["inputIdentities"]})
            result["retainedActualActions"]=retained;result["retainedReceipt"]=str(prior);result["link"]=proof
        else:
            q,_=run("inspect",[driver,"sdk","inspect","--root",sdk,"--target","linux-x64","--json","--component","freestanding-runtime"],"inspect")
            assert q.returncode==0,q.stderr;assert json.loads(q.stdout)["accepted"]
            base=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23","--sysroot="+str(sdk/"sysroot"),"--sdk-component=freestanding-runtime","-ffreestanding","-fno-exceptions","-nostdinc","-nostdinc++","-O0"]
            products=[]
            source_rows=[("consumer",repo/"dev/tests/fixtures/native_counted_fs_paths/main.cpp",False)]
            if not a.installed:source_rows=[("paths",repo/"sdk/runtime/filesystem.cpp",True),("canonical",repo/"sdk/runtime/filesystem_links.cpp",True),*source_rows]
            for label,src,provider in source_rows:
                obj=out/(label+".obj");diag=out/(label+".diagnostics.json");deps=out/(label+".dependencies.json")
                q,_=run(label+"-compile",[*base,*(["-DCX_NATIVE_SELECTED_FS_PATHS=1"] if provider else ["-DCX_NATIVE_INSTALLED_FS_PATHS=1"] if a.installed else []),
                    "--diagnostic-facts="+str(diag),"--dependency-facts="+str(deps),"-c",src,"-o",obj],"compile")
                if q.returncode:
                    assert not obj.exists();return save("blocked",{"phase":label,"rc":q.returncode,"stderr":q.stderr.decode(errors="replace")})
                data=obj.read_bytes();assert data[:6]==b"\x7fELF\x02\x01" and int.from_bytes(data[16:18],"little")==1
                dep=json.loads(deps.read_text());assert dep["accepted"] and dep["source"]==str(src) and dep["objectBytes"]==len(data)
                if a.installed:
                    actual={Path(x["path"]).resolve() for x in dep["inputs"]}
                    expected=sdk/"sysroot/usr/lib/cxc/freestanding-fs-paths/include/cx/filesystem_path_native.hpp"
                    assert expected in actual and all(x.is_relative_to(sdk/"sysroot") or x==src for x in actual)

                products.append(obj);objects.append({"source":str(src),"objectBytes":len(data),"inputBytes":dep["inputBytes"],"inputIdentities":dep["inputIdentities"]})
                if provider:
                    r=subprocess.run(["readelf","-W","-h","-S","-s","-g","-r",str(obj)],cwd=root,env=env,capture_output=True,timeout=15)
                    (out/(label+".elf.txt")).write_bytes(r.stdout);assert r.returncode==0,r.stderr
            app=out/"paths.app";facts=out/"link.json"
            q,_=run("link",[driver,"--backend=native","--target=linux","--compile-device=cpu","--sysroot="+str(sdk/"sysroot"),"--sdk-component=freestanding-runtime","-ffreestanding","--linker=cxclinker","--link-facts",facts,*products,"-o",app],"link")
            if q.returncode:return save("blocked",{"phase":"link","rc":q.returncode,"stderr":q.stderr.decode(errors="replace")})
            proof=json.loads(facts.read_text())["proof"];assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"] and proof["executableBytes"]==app.stat().st_size
            if a.installed:
                assert proof["sdkFsPathsMembersDecoded"]==2 and proof["sdkFsPathsMembersSelected"]==2 and Path(proof["sdkFsPathsArchive"])==sdk/"sysroot/usr/lib/cxc/freestanding-fs-paths/libcxrt-fs-paths.a"
            result["link"]=proof
        leaf=root/"leaf.bin"
        with leaf.open("wb") as f:f.write(b"owned!\n");f.truncate(4294967303)
        leaf.chmod(0o600);os.utime(leaf,ns=(2200000000123456789,2200000000123456789))
        os.link(leaf,root/"hardlink");(root/"leaf-link").symlink_to("leaf.bin");(root/"dangling").symlink_to("missing")
        initial=leaf.stat()
        (out/"fixture-host.json").write_text(json.dumps({"root":str(root),"logicalBytes":initial.st_size,"blocks":initial.st_blocks,
            "mtimeNs":initial.st_mtime_ns,"links":initial.st_nlink,"mode":initial.st_mode},indent=2))
        assert initial.st_size==4294967303 and initial.st_mtime_ns==2200000000123456789 and initial.st_nlink==2
        deep=root
        while len(str(deep))<=300:deep=deep/("owned-"+("x"*65));deep.mkdir(mode=0o700)
        q,trace=run("target",[app,root,deep],"target","execve,getcwd,chdir,newfstatat,openat,readlinkat,close,mmap,munmap")
        if q.returncode!=42:return save("blocked",{"phase":"target","rc":q.returncode,"stderr":q.stderr.decode(errors="replace")})
        assert not q.stdout and not q.stderr
        final=leaf.stat();assert (initial.st_dev,initial.st_ino,initial.st_size,initial.st_mtime_ns,initial.st_nlink)==(final.st_dev,final.st_ino,final.st_size,final.st_mtime_ns,final.st_nlink)
        with leaf.open("rb") as f:assert f.read(7)==b"owned!\n"
        rows={k:[l for l in trace.splitlines() if re.search(r"\b"+k+r"\(",l)] for k in ("getcwd","chdir","newfstatat","openat","readlinkat","close","mmap","munmap")}
        assert any("ERANGE" in l for l in rows["getcwd"]) and any("AT_SYMLINK_NOFOLLOW" in l for l in rows["newfstatat"])
        assert any("ENOTDIR" in l for l in rows["newfstatat"]) and any("ENOENT" in l for l in rows["newfstatat"])
        assert len(rows["chdir"])==3 and any("ENOENT" in l for l in rows["chdir"])
        assert len(rows["openat"])==3 and len(rows["close"])==2 and all("O_PATH" in l and "O_CLOEXEC" in l for l in rows["openat"])
        assert len(rows["readlinkat"])>=3 and all('"/proc/self/fd/' in l for l in rows["readlinkat"])
        maps=collections.Counter();unmaps=collections.Counter()
        for l in rows["mmap"]:
            m=re.search(r"mmap\([^,]+,\s*(\d+),.*\)\s+=\s+(0x[0-9a-f]+)",l)
            assert m,l;maps[(m[2],int(m[1]))]+=1
        for l in rows["munmap"]:
            m=re.search(r"munmap\((0x[0-9a-f]+),\s*(\d+)\)\s+=\s+0",l)
            assert m,l;unmaps[(m[1],int(m[2]))]+=1
        assert maps==unmaps and maps
        result["actualSyscalls"]={k:len(v) for k,v in rows.items()}
        result["actualPhysical"]={"maps":sum(maps.values()),"unmaps":sum(unmaps.values()),"mapBytes":sum(n*c for (_,n),c in maps.items()),"leafLogicalBytes":final.st_size,"leafAllocatedBlocks":final.st_blocks,"mtimeNs":final.st_mtime_ns,"deepPathBytes":len(str(deep)),"ownedInputsUnchanged":True,"childOnlyCwd":True}
        return save("accepted")
if __name__=="__main__":raise SystemExit(main())
