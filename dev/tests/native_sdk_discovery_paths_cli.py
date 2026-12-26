#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual CXC SDK discovery path/manifest boundary. All files fixture-owned."""
import argparse
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import time

MANIFEST=(
    '{"schema":"cxc.sdk.v1","profile":"native-minimal","version":"0.1.0",'
    '"host":"linux","triple":"x86_64-pc-linux-gnu","frontend":"bin/cxc",'
    '"sysroot":"sysroot","files":{"bin/cxc":{"kind":"native-driver"}}}'
).encode()

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler",required=True,type=Path)
    parser.add_argument("--directory",required=True,type=Path)
    args=parser.parse_args()
    compiler=args.compiler.resolve(strict=True)
    evidence=args.directory.resolve();evidence.mkdir(parents=True,exist_ok=True)
    results={}
    with tempfile.TemporaryDirectory(prefix="paths-",dir=evidence) as temporary:
        arena=Path(temporary)
        root=arena/"SDK 空格"
        driver=root/"bin/cxc"
        meta=root/"share/cxc/sdk.json"
        sysroot=root/"sysroot"
        driver.parent.mkdir(parents=True);meta.parent.mkdir(parents=True);sysroot.mkdir()
        shutil.copy2(compiler,driver)
        meta.write_bytes(MANIFEST)
        empty=arena/"empty-path";empty.mkdir()
        env={**os.environ,"PATH":str(empty)}
        def run(label,*,executable=driver,path=root,error=None):
            start=time.monotonic_ns()
            r=subprocess.run([str(executable),"sdk","inspect","--root",str(path),
              "--target","linux-x64","--json"],cwd=arena,env=env,capture_output=True,timeout=30)
            elapsed=time.monotonic_ns()-start
            (evidence/(label+".stdout")).write_bytes(r.stdout)
            (evidence/(label+".stderr")).write_bytes(r.stderr)
            results[label]={"rc":r.returncode,"elapsed_ns":elapsed}
            if error is not None:
                assert r.returncode==2 and not r.stdout and error in r.stderr.decode(),(label,r.stderr,r.stdout)
                results[label]["diagnostic"]=r.stderr.decode().strip()
                print(label+" PASS rejected: "+r.stderr.decode().strip())
                return
            assert r.returncode==0 and not r.stderr,(label,r.stderr)
            doc=json.loads(r.stdout)
            assert doc["accepted"] and doc["root"]==str(root) and doc["driver"]==str(driver),doc
            assert doc["driverIdentity"]=="same-file" and doc["manifest"]==str(meta) and doc["sysroot"]==str(sysroot),doc
            assert doc["work"]["manifestBytes"]==len(meta.read_bytes()) and doc["work"]["driverBytes"]==64,doc
            assert doc["components"]["headers"]==doc["components"]["libraries"]=={
                "available":False,"kind":"deferred","path":None},doc
            results[label]["actual"]=doc
            print(label+" PASS")
            return doc
        first=run("native-unicode-root")
        # Unrequested, explicitly deferred descendants may themselves be
        # links. Discovery must neither follow nor diagnose those paths.
        (sysroot/"include").symlink_to(arena,target_is_directory=True)
        (sysroot/"lib").symlink_to(arena,target_is_directory=True)
        assert run("optional-links-not-probed")==first
        (sysroot/"include").unlink();(sysroot/"lib").unlink()
        alias=arena/"sdk-link";alias.symlink_to(root,target_is_directory=True)
        run("root-link",path=alias,error="linked or non-directory component")
        run("root-dotdot",path=str(root)+"/../"+root.name,error="explicit absolute normalized path")
        saved=arena/"manifest-saved";meta.rename(saved);meta.symlink_to(saved)
        run("manifest-link",error="manifest share/cxc/sdk.json is missing, linked or not a regular file")
        meta.unlink();saved.rename(meta)
        sysroot.rmdir();sysroot.symlink_to(arena,target_is_directory=True)
        run("sysroot-link",error="sysroot is missing, linked or not a directory")
        sysroot.unlink();sysroot.mkdir()
        saved_driver=arena/"driver-saved";driver.rename(saved_driver);driver.symlink_to(saved_driver)
        # Execute only the actual real CXC, not a fake or a link-discovered file.
        run("driver-link",executable=saved_driver,error="bin/cxc is missing, linked or not a regular executable")
        driver.unlink();saved_driver.rename(driver)
        meta.write_bytes(MANIFEST.replace(b'"schema"',b'"schema":"cxc.sdk.v1","sch\\u0065ma"'))
        run("duplicate-escaped-field",error="duplicate native SDK manifest field: schema")
        meta.write_bytes(MANIFEST.replace(b'"kind":"native-driver"',b'"kind":"hosted-driver"'))
        run("wrong-driver-kind",error="native SDK driver component kind mismatch")
        meta.write_bytes(b" "*16385)
        run("manifest-too-large",error="manifest exceeds its bounded size")
        meta.write_bytes(MANIFEST)
        assert run("valid-recovery")==first
    (evidence/"observations.json").write_text(json.dumps(results,ensure_ascii=False,indent=2)+"\n")
    print("NATIVE_SDK_DISCOVERY_PATHS_CLI_PASS cases="+str(len(results)))
if __name__=="__main__":
    main()
