#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Genuine minimal SDK installation, archive closure and independent Native consumption."""
import argparse
import json
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import time

HEADERS=("limits.h","stdint.h","stddef.h","string.h","climits","cstdint","cstddef","cstring","float.h","cfloat")
MEMBERS=("memory.obj","string.obj")
SRC=Path(__file__).resolve().parent/"fixtures/s16-native-sdk"
INSTALLER=Path(__file__).resolve().parents[2]/"sdk/install_native_minimal.py"

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",required=True,type=Path)
    p.add_argument("--archive-unit",required=True,type=Path)
    p.add_argument("--installer",type=Path,default=INSTALLER)
    p.add_argument("--fixture",type=Path,default=SRC)
    audit=p.add_mutually_exclusive_group(required=True)
    audit.add_argument("--strace",type=Path);audit.add_argument("--without-process-audit",action="store_true")
    p.add_argument("--audit-log",type=Path)
    a=p.parse_args()
    compiler=a.compiler.resolve(strict=True);unit=a.archive_unit.resolve(strict=True)
    installer=a.installer.resolve(strict=True);source=a.fixture.resolve(strict=True)
    tracer=a.strace.resolve(strict=True) if a.strace else None
    log=a.audit_log.resolve() if a.audit_log else None
    if log and not tracer:p.error("--audit-log requires --strace")
    if log:log.write_text("")
    observed={"installer":0,"native":0,"unit":0,"execute":0}
    with tempfile.TemporaryDirectory(prefix="cxc-s16-runtime-") as tmp:
        work=Path(tmp).resolve();root=work/"installed";client=work/"independent-user"
        client.mkdir()
        for name in ("runtime-user.cpp","string-only-user.cpp"):
            shutil.copy2(source/name,client/name)
        sysroot=root/"sysroot";includes=sysroot/"usr/include"
        archive=sysroot/"usr/lib/libcxrt-minimal.a"
        cxc=root/"bin/cxc";manifest=root/"share/cxc/sdk.json"
        interpreter=Path(sys.executable).resolve()
        def run(label,argv,*,expected=0,error=None,role="native",cwd=client):
            path=work/(label+".trace")
            traced=[str(tracer),"-f","-qq","-yy","-s","512","-e",
                "trace=execve,execveat,open,openat,openat2,newfstatat,stat,statx,lstat,read,pread64,getdents64",
                "-o",str(path),"--",*argv] if tracer else argv
            t=time.monotonic_ns()
            r=subprocess.run(traced,cwd=cwd,capture_output=True,text=True,timeout=120)
            ns=time.monotonic_ns()-t
            if tracer:
                raw=path.read_text()
                if log:
                    with log.open("a") as f:f.write(f"=== {label} role={role} ===\n{raw}\n")
                execs=[json.loads(v) for v in re.findall(r'execve\(("(?:[^"\\]|\\.)*"),',raw)]
                assert execs and "execveat(" not in raw and Path(execs[0]).resolve()==Path(argv[0]).resolve(),(label,raw)
                allowed={Path(argv[0]).resolve()}
                if role=="installer":allowed.update({compiler,cxc.resolve()})
                # Installer is the explicitly invoked Python packaging step.
                # Its children can only be the genuine requested CXC or the
                # copy it stages. No host C++ frontend, archive tool or linker.
                def approved(q):
                    candidate=Path(q).resolve()
                    if candidate in allowed:return True
                    if role!="installer" or not candidate.is_relative_to(work):return False
                    parts=candidate.relative_to(work).parts
                    # Installer compiles and verifies with its freshly copied
                    # driver under one actual private prepublication directory.
                    return len(parts)==3 and parts[0].startswith(".cxc-native-sdk-") and parts[1:]==("bin","cxc")
                assert all(approved(q) for q in execs),(label,execs)
                observed[role]+=len(execs)
                scoped=[s for s in raw.splitlines() if str(root) in s]
                if label.startswith("installed-inspect"):
                    assert not any("getdents64(" in q or "/unrelated/" in q for q in scoped),(label,scoped)
                print(label+" actual scoped file operations "+json.dumps({
                  "opens":sum(bool(re.search(r"\bopen(?:at2?)?\(",s)) for s in scoped),
                  "stats":sum(bool(re.search(r"\b(?:newfstatat|statx|stat|lstat)\(",s)) for s in scoped),
                  "reads":sum(bool(re.search(r"\b(?:read|pread64)\(",s)) for s in scoped),
                  "directory_scans":sum("getdents64(" in s for s in scoped)},sort_keys=True),flush=True)
            if error:
                assert 0<r.returncode<126 and re.search(error,r.stderr,re.I),(label,r.returncode,r.stderr,r.stdout)
                print(label+" reject: "+next(s for s in r.stderr.splitlines() if re.search(error,s,re.I)),flush=True)
            else:assert r.returncode==expected,(label,r.returncode,r.stderr,r.stdout)
            print(f"{label}: rc={r.returncode} elapsed_ns={ns} role={role} exec_audit={'actual' if tracer else 'not-observed'}",flush=True)
            return r
        receipt=run("install",[str(interpreter),str(installer),"--compiler",str(compiler),"--root",str(root),"--target","linux-x64","--json"],role="installer")
        installed=json.loads(receipt.stdout)
        assert installed["schema"]=="cxc.native-sdk-install.v1" and installed["accepted"] is True
        assert (installed["root"],installed["driver"],installed["sysroot"],installed["archive"])==tuple(map(str,(root,cxc,sysroot,archive)))
        assert installed["headerFiles"]==10 and installed["archiveMembers"]==2 and installed["runtimeCompileElapsedNs"]>0,installed
        print("actual install receipt "+json.dumps(installed,sort_keys=True),flush=True)
        for n in HEADERS:assert (includes/n).is_file() and not (includes/n).is_symlink()
        assert cxc.is_file() and not cxc.is_symlink() and manifest.is_file()
        raw=archive.read_bytes()
        assert raw[:8]==b"!<arch>\n"
        assert 0<len(raw)<=1024*1024
        physical_members=[]
        offset=8
        while offset<len(raw):
            assert offset+60<=len(raw) and raw[offset+58:offset+60]==b"`\n"
            name=raw[offset:offset+16].decode("ascii").rstrip()
            size=int(raw[offset+48:offset+58].decode("ascii").strip())
            payload=offset+60
            assert 0<size<=len(raw)-payload
            if name!="/":
                assert raw[payload:payload+6]==b"\x7fELF\x02\x01" and struct.unpack_from("<HH",raw,payload+16)==(1,62)
                physical_members.append((name.rstrip("/"),size))
            offset=payload+size+(size&1)
        assert offset==len(raw) and tuple(n for n,_ in physical_members)==MEMBERS,physical_members
        assert installed["runtimeObjectBytes"]==sum(size for _,size in physical_members),installed
        print("actual archive member bytes "+json.dumps(physical_members),flush=True)
        native_direct=run("archive-validator-unit",[str(unit),str(archive)],role="unit")
        assert "S16_NATIVE_SDK_ARCHIVE_VALIDATION_PASS valid_members=2 rejected=7" in native_direct.stdout
        print(native_direct.stdout,end="",flush=True)
        layout=json.loads(run("installed-inspect",[str(cxc),"sdk","inspect","--root",str(root),"--target","linux-x64","--json"]).stdout)
        assert layout["accepted"] is True and layout["profile"]=="native-minimal" and layout["root"]==str(root),layout
        assert layout["schema"]=="cxc.native-sdk-discovery.v1" and layout["scope"]=="native-sdk-layout-v1"
        assert layout["backend"]=="native" and layout["frontend"]=="CXCfronted" and layout["driverIdentity"]=="same-file"
        assert (layout["version"],layout["host"],layout["target"],layout["triple"])==("0.1.0","linux","linux-x64","x86_64-pc-linux-gnu")
        assert (layout["abi"],layout["objectFormat"],layout["pointerBytes"],layout["longBytes"])==("x86-64-sysv-itanium","elf64",8,8)
        assert (layout["manifest"],layout["driver"],layout["sysroot"])==tuple(map(str,(manifest,cxc,sysroot)))
        for n in ("frontend","linker","runtime"):
            assert layout["components"][n]["available"] is True and layout["components"][n]["path"]==str(cxc)
        cap=layout["capabilities"]
        assert cap["nativeCompile"] is True and cap["staticTls"] is True
        assert cap["strictScope"]=="native-runtime-scope-v1" and cap["linkProofScope"]=="native-link-scope-v1"
        assert cap["runtimeModel"]=="course-initial-thread"
        assert layout["components"]["headers"]["available"] and layout["components"]["libraries"]["available"],layout
        # Migrate the distinct S15 no-unrequested-scan contract to the
        # actual complete installed layout instead of accepting old roots.
        noise=sysroot/"unrelated";noise.mkdir()
        for i in range(2048):(noise/f"unused-{i:04d}.txt").touch()
        crowded=json.loads(run("installed-inspect-unrequested-tree",[str(cxc),"sdk","inspect","--root",str(root),"--target","linux-x64","--json"]).stdout)
        assert crowded==layout,(crowded,layout)
        print("installed noise invariant actual work "+json.dumps(crowded["work"],sort_keys=True),flush=True)
        workcounts=layout["work"]
        assert (workcounts["headerFiles"],workcounts["archiveMembers"],workcounts["archiveBytes"],workcounts["driverBytes"])==(10,2,len(raw),64),layout
        assert workcounts["manifestBytes"]==manifest.stat().st_size and workcounts["pathProbes"]>0,layout
        physical={"headers":{n:(includes/n).stat().st_size for n in HEADERS},
                  "driver_bytes":cxc.stat().st_size,"manifest_bytes":manifest.stat().st_size,"archive_bytes":len(raw)}
        assert installed["headerBytes"]==sum(physical["headers"].values())
        assert installed["archiveBytes"]==physical["archive_bytes"] and installed["installedBytes"]==sum(physical["headers"].values())+physical["driver_bytes"]+physical["manifest_bytes"]+physical["archive_bytes"]
        print("actual installed material "+json.dumps(physical,sort_keys=True),flush=True)
        print("actual installed discovery "+json.dumps(layout,sort_keys=True),flush=True)

        profile=[str(cxc),"--backend=native","--compile-device=cpu","--target=linux","-std=c++23",
                 "--sysroot="+str(sysroot),"-O0"]
        link=[str(cxc),"--backend=native","--compile-device=cpu","--target=linux","--linker=cxclinker","--sysroot="+str(sysroot)]
        for name,selected in (("runtime-user",2),("string-only-user",1)):
            out=name+".obj";deps=name+".d"
            run(name+"-compile",profile+["-MD","-MF",deps,"-c",name+".cpp","-o",out])
            image=(client/out).read_bytes()
            assert image[:6]==b"\x7fELF\x02\x01" and struct.unpack_from("<HH",image,16)==(1,62)
            dep=(client/deps).read_text()
            assert str(includes/"cstring") in dep and str(includes/"string.h") in dep,(name,dep)
            if selected==2:
                for h in ("cstdint","stdint.h","cstddef","stddef.h"):
                    assert str(includes/h) in dep,(name,h,dep)
            print(name+" actual independent dependency file "+repr(dep),flush=True)
            facts=name+".json"
            result=run(name+"-link",link+["--stats","--emit-link-facts="+facts,out,"-o",name])
            rows=[s for s in result.stderr.splitlines() if s.startswith("cppgm link stats: ")]
            assert len(rows)==1,result.stderr
            counts=dict(re.findall(r"(\w+)=([^\s]+)",rows[0]))
            print(name+" actual link producer "+json.dumps(counts,sort_keys=True),flush=True)
            proof=json.loads((client/facts).read_text())["proof"]
            print(name+" actual installed-link proof "+json.dumps(proof,sort_keys=True),flush=True)
            assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"],proof
            assert proof["sdkScope"]=="native-sdk-installed-v1" and proof["sdkRoot"]==str(root) and proof["sdkSysroot"]==str(sysroot)
            assert proof["sdkRuntimeArchive"]==str(archive) and proof["sdkRuntimeMembersDecoded"]==2
            assert proof["sdkRuntimeMembersSelected"]==selected,proof
            assert int(counts["archive_member_decodes"])==2 and int(counts["archive_selected_members"])==selected
            assert proof["relocations"]>0 and proof["executableBytes"]==(client/name).stat().st_size
            run(name+"-execute",[str(client/name)],expected=42,role="execute")
        # Use the already compiled genuine object for negatives. SDK runtime
        # discovery must refuse rather than silently fall back to builtins
        # or publish a partially linked program. Restore only our own files.
        marker=b"prior artifact sentinel\n";(client/"keep").write_bytes(marker)
        saved=archive.with_suffix(".saved")
        archive.rename(saved)
        run("missing-runtime",link+["runtime-user.obj","-o","keep"],error=r"runtime archive.*(missing|regular|directory|unavailable|linked)")
        assert (client/"keep").read_bytes()==marker
        archive.mkdir()
        run("wrong-kind-runtime",link+["runtime-user.obj","-o","wrong-kind"],error=r"runtime archive.*(missing|regular|directory|unavailable|linked)")
        assert not (client/"wrong-kind").exists()
        archive.rmdir()
        archive.symlink_to(saved.name)
        run("linked-runtime",link+["runtime-user.obj","-o","linked"],error=r"runtime archive.*(missing|regular|directory|unavailable|linked)")
        assert not (client/"linked").exists()
        archive.unlink()
        archive.write_bytes(raw[:20])
        run("truncated-runtime",link+["runtime-user.obj","-o","truncated"],error=r"native SDK runtime archive: malformed archive")
        assert not (client/"truncated").exists()
        archive.unlink();saved.rename(archive)
        assert archive.is_file()
        print(f"S16_NATIVE_SDK_RUNTIME_TRACE_PASS installed_headers=8 runtime_members=2 both=2 string_only=1 "
              f"runtime42=42 string42=42 rejected=4 exec_audit={'passed' if tracer else 'not-observed'} observed={json.dumps(observed,sort_keys=True)}",flush=True)

if __name__=="__main__":main()
