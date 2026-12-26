#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual CXC native-minimal SDK discovery: selected files, bounded work, no scan."""
import argparse
import json
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import time

DOCUMENT={
    "schema":"cxc.sdk.v1","profile":"native-minimal","version":"0.1.0",
    "host":"linux","triple":"x86_64-pc-linux-gnu","frontend":"bin/cxc",
    "sysroot":"sysroot","files":{"bin/cxc":{"kind":"native-driver"}},
}
NOISE=2048

def encoded(doc):
    return (json.dumps(doc,sort_keys=True,separators=(",",":"))+"\n").encode()

def inspect_components(report,driver,sysroot):
    components=report["components"]
    # Public API gives one record per named capability. All executable
    # mechanisms refer to the actual same-file native driver; deferred
    # headers/libraries are unavailable and are never discovered as files.
    assert isinstance(components,dict),components
    assert set(components)=={"driver","frontend","linker","runtime","sysroot","headers","libraries"},components
    assert components["driver"]=={"available":True,"kind":"file","path":str(driver)},components
    for name in ("frontend","linker","runtime"):
        assert components[name]=={"available":True,"kind":"in-process","path":str(driver)},components
    assert components["sysroot"]=={"available":True,"kind":"directory","path":str(sysroot)},components
    for name in ("headers","libraries"):
        assert components[name]=={"available":False,"kind":"deferred","path":None},components

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",required=True,type=Path)
    a=p.add_mutually_exclusive_group(required=True)
    a.add_argument("--strace",type=Path)
    a.add_argument("--without-process-audit",action="store_true")
    p.add_argument("--audit-log",type=Path)
    p=p.parse_args()
    compiler=p.compiler.resolve(strict=True)
    tracer=p.strace.resolve(strict=True) if p.strace else None
    alog=p.audit_log.resolve() if p.audit_log else None
    if alog and not tracer:raise ValueError("--audit-log requires --strace")
    if alog:alog.write_text("")
    observed=0
    with tempfile.TemporaryDirectory(prefix="cxc-s15-sdk-") as tmp:
        work=Path(tmp).resolve()
        root=work/"native sdk"
        driver=root/"bin/cxc"
        manifest=root/"share/cxc/sdk.json"
        sysroot=root/"sysroot"
        driver.parent.mkdir(parents=True);manifest.parent.mkdir(parents=True);sysroot.mkdir()
        # Copy the actual just-source-built executable, don't invoke a
        # wrapper, stand-in, foreign compiler or rewritten component.
        shutil.copy2(compiler,driver)
        data=encoded(DOCUMENT);manifest.write_bytes(data)
        assert driver.is_file() and not driver.is_symlink() and driver.stat().st_size>64

        def run(label,*,executable=driver,selected=root,target="linux-x64",error=None):
            nonlocal observed
            argv=[str(executable),"sdk","inspect","--root",str(selected),"--target",target,"--json"]
            path=work/(label+".trace")
            cmd=([str(tracer),"-f","-qq","-yy","-s","512","-e",
                "trace=execve,execveat,open,openat,openat2,newfstatat,stat,statx,lstat,readlink,readlinkat,getdents64,read,pread64",
                "-o",str(path),"--",*argv] if tracer else argv)
            start=time.monotonic_ns()
            result=subprocess.run(cmd,cwd=work,capture_output=True,text=True,timeout=60)
            elapsed=time.monotonic_ns()-start
            audit=""
            if tracer:
                audit=path.read_text()
                if alog:
                    with alog.open("a") as f:f.write(f"=== {label} ===\n{audit}\n")
                paths=[json.loads(v) for v in re.findall(r'execve\(("(?:[^"\\]|\\.)*"),',audit)]
                assert paths and "execveat(" not in audit and all(Path(q).resolve()==executable.resolve() for q in paths),(label,audit)
                observed+=len(paths)
                # Do not scan component trees or touch unrelated files.
                # Loader's own system library probes are separate events.
                scoped=[x for x in audit.splitlines() if str(root) in x]
                assert not any("getdents64(" in x or "/unrelated/" in x for x in scoped),(label,scoped)
                print(label+" observed scoped file operations "+json.dumps({
                    "opens":sum(bool(re.search(r"\bopen(?:at2?)?\(",s)) for s in scoped),
                    "stats":sum(bool(re.search(r"\b(?:newfstatat|statx|stat|lstat)\(",s)) for s in scoped),
                    "readlinks":sum("readlink(" in s or "readlinkat(" in s for s in scoped),
                    "reads":sum("read(" in s or "pread64(" in s for s in scoped),
                    "directory_scans":sum("getdents64(" in s for s in scoped),
                },sort_keys=True),flush=True)
            if error:
                assert 0<result.returncode<126 and re.search(error,result.stderr,re.I),(label,result.returncode,result.stderr,result.stdout)
                # A rejected descriptor may not publish an accepted JSON
                # discovery, irrespective of which controlled path failed.
                if result.stdout.strip():
                    doc=json.loads(result.stdout)
                    assert not doc.get("accepted",False),(label,doc)
                print(label+" reject: "+next(s for s in result.stderr.splitlines() if re.search(error,s,re.I)),flush=True)
                doc=None
            else:
                assert result.returncode==0,(label,result.returncode,result.stderr,result.stdout)
                doc=json.loads(result.stdout)
                assert doc["schema"]=="cxc.native-sdk-discovery.v1" and doc["scope"]=="native-sdk-layout-v1" and doc["accepted"] is True,doc
                assert doc["backend"]=="native" and doc["frontend"]=="CXCfronted" and doc["profile"]=="native-minimal",doc
                assert (doc["version"],doc["host"],doc["target"],doc["triple"])==("0.1.0","linux","linux-x64","x86_64-pc-linux-gnu"),doc
                assert (doc["abi"],doc["objectFormat"],doc["pointerBytes"],doc["longBytes"])==("x86-64-sysv-itanium","elf64",8,8),doc
                assert (doc["root"],doc["manifest"],doc["driver"],doc["sysroot"])==tuple(map(str,(root,manifest,driver,sysroot))),doc
                assert doc["driverIdentity"]=="same-file",doc
                inspect_components(doc,driver,sysroot)
                cap=doc["capabilities"]
                assert cap["nativeCompile"] is True and cap["staticTls"] is True
                assert cap["strictScope"]=="native-runtime-scope-v1" and cap["linkProofScope"]=="native-link-scope-v1"
                assert cap["runtimeModel"]=="course-initial-thread"
                workcounts=doc["work"]
                assert workcounts["manifestBytes"]==len(data)
                assert isinstance(workcounts["pathProbes"],int) and workcounts["pathProbes"]==13
                assert isinstance(workcounts["driverBytes"],int) and workcounts["driverBytes"]==64
                if tracer:
                    assert any(str(manifest) in s and ("openat(" in s or "open(" in s or "openat2(" in s) for s in audit.splitlines()),audit
                    assert any(str(driver) in s and ("openat(" in s or "open(" in s or "openat2(" in s) for s in audit.splitlines()),audit
                print(label+" actual discovery "+json.dumps(doc,sort_keys=True),flush=True)
            print(f"{label}: rc={result.returncode} elapsed_ns={elapsed} audit={'actual' if tracer else 'not-observed'}",flush=True)
            return doc

        first=run("minimal")
        # Positive invariance test, not a speed benchmark: the actual
        # requested layout/components don't change if a large unrequested
        # descendant tree is present. All noise is fixture-owned tiny files.
        noise=root/"sysroot/unrelated";noise.mkdir()
        for i in range(NOISE):
            (noise/f"unused-{i:04d}.txt").touch()
        crowded=run("unrequested-tree")
        assert crowded==first,(crowded,first)
        # Root identity cannot be transferred to a foreign executable merely
        # by pointing its inspection at the same staged descriptor.
        run("different-driver",executable=compiler,error=r"native SDK bin/cxc is not the running CXC executable")
        run("unsupported-target",target="s15-unknown-target",error=r"unsupported Native SDK target: s15-unknown-target")
        manifest.unlink()
        run("missing-manifest",error=r"native SDK manifest share/cxc/sdk\.json is missing, linked or not a regular file")
        manifest.write_bytes(b'{"schema":')
        run("malformed-manifest",error=r"manifest|JSON|parse|descriptor")
        wrong=dict(DOCUMENT,triple="x86_64-w64-mingw32")
        manifest.write_bytes(encoded(wrong))
        run("wrong-triple",error=r"native SDK manifest triple mismatch")
        wrong=dict(DOCUMENT,frontend="../bin/cxc")
        manifest.write_bytes(encoded(wrong))
        run("wrong-component-path",error=r"native SDK manifest frontend mismatch")
        manifest.write_bytes(data)
        sysroot.rename(root/"sysroot-saved")
        run("missing-sysroot",error=r"native SDK sysroot is missing, linked or not a directory")
        sysroot.write_text("not a directory\n")
        run("wrong-sysroot-kind",error=r"native SDK sysroot is missing, linked or not a directory")
        sysroot.unlink()
        (root/"sysroot-saved").rename(sysroot)
        assert (root/"bin/cxc").is_file() and manifest.read_bytes()==data
        print(f"S15_NATIVE_SDK_DISCOVERY_PASS unrelated_files={NOISE} positives=2 negatives=8 "
              f"actual_path_probes={first['work']['pathProbes']} driver_header_bytes={first['work']['driverBytes']} "
              f"exec_audit={'passed' if tracer else 'not-observed'} observed_cxc_execs={observed}",flush=True)

if __name__=="__main__":main()
