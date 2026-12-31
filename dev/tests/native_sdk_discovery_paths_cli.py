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
    parser.add_argument("--sdk",required=True,type=Path)
    parser.add_argument("--directory",required=True,type=Path)
    args=parser.parse_args()
    installed=args.sdk.resolve(strict=True)
    evidence=args.directory.resolve();evidence.mkdir(parents=True,exist_ok=True)
    results={}
    with tempfile.TemporaryDirectory(prefix="paths-",dir=evidence) as temporary:
        arena=Path(temporary)
        root=arena/"SDK 空格"
        driver=root/"bin/cxc"
        meta=root/"share/cxc/sdk.json"
        sysroot=root/"sysroot"
        driver.parent.mkdir(parents=True);meta.parent.mkdir(parents=True);sysroot.mkdir()
        # Link only the exact installed genuine driver inode. All other
        # fixture material is a private, ordinary copy before mutation.
        os.link(installed/"bin/cxc",driver)
        data=(installed/"share/cxc/sdk.json").read_bytes()
        descriptor=json.loads(data)
        meta.write_bytes(data)
        include=sysroot/"usr/include";include.mkdir(parents=True)
        lib=sysroot/"usr/lib";lib.mkdir(parents=True)
        for name in ("limits.h","stdint.h","stddef.h","string.h","climits","cstdint","cstddef","cstring","float.h","cfloat"):
            shutil.copyfile(installed/"sysroot/usr/include"/name,include/name)
        runtime=lib/"libcxrt-minimal.a"
        shutil.copyfile(installed/"sysroot/usr/lib/libcxrt-minimal.a",runtime)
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
            assert doc["components"]["headers"]["available"] and doc["components"]["headers"]["path"]==str(include),doc
            assert doc["components"]["libraries"]["available"],doc
            assert doc["work"]["headerFiles"]==10 and doc["work"]["archiveMembers"]==2 and doc["work"]["archiveBytes"]==runtime.stat().st_size,doc
            assert doc["work"].get("headerBytes",0)==0,doc
            results[label]["actual"]=doc
            print(label+" PASS")
            return doc
        first=run("native-unicode-root")
        # Unrequested descendants outside the declared usr layout are not
        # probed even when they are links.
        (sysroot/"include").symlink_to(arena,target_is_directory=True)
        (sysroot/"lib").symlink_to(arena,target_is_directory=True)
        assert run("unrequested-links-not-probed")==first
        (sysroot/"include").unlink();(sysroot/"lib").unlink()
        alias=arena/"sdk-link";alias.symlink_to(root,target_is_directory=True)
        run("root-link",path=alias,error="linked or non-directory component")
        run("root-dotdot",path=str(root)+"/../"+root.name,error="explicit absolute normalized path")
        saved=arena/"manifest-saved";meta.rename(saved);meta.symlink_to(saved)
        run("manifest-link",error="manifest share/cxc/sdk.json is missing, linked or not a regular file")
        meta.unlink();saved.rename(meta)
        saved_sysroot=arena/"sysroot-saved";sysroot.rename(saved_sysroot)
        sysroot.symlink_to(arena,target_is_directory=True)
        run("sysroot-link",error="sysroot is missing, linked or not a directory")
        sysroot.unlink();saved_sysroot.rename(sysroot)
        saved_driver=arena/"driver-saved";driver.rename(saved_driver);driver.symlink_to(saved_driver)
        # Execute only the actual real CXC, not a fake or a link-discovered file.
        run("driver-link",executable=saved_driver,error="bin/cxc is missing, linked or not a regular executable")
        driver.unlink();saved_driver.rename(driver)
        meta.write_bytes(data.replace(b'"schema"',b'"schema":"cxc.sdk.v1","sch\\u0065ma"'))
        run("duplicate-escaped-field",error="duplicate native SDK manifest field: schema")
        wrong=json.loads(data);wrong["files"]["bin/cxc"]["kind"]="hosted-driver"
        meta.write_text(json.dumps(wrong))
        run("wrong-driver-kind",error="native SDK component kind mismatch: bin/cxc")
        for size in (16383,16384,16385,20479,20480,20481):
            assert len(data)<=size
            meta.write_bytes(data.ljust(size))
            run(f"manifest-{size}")
        meta.write_bytes(data.ljust(32*1024))
        run("manifest-at-limit")
        meta.write_bytes(data.ljust(32*1024+1))
        run("manifest-too-large",error="manifest exceeds its bounded size")
        meta.write_bytes(MANIFEST)
        run("old-driver-only-incomplete",error="native SDK files are missing required components")
        meta.write_bytes(data)
        path_header=include/"cstdint";saved_header=arena/"header-saved";path_header.rename(saved_header)
        run("header-missing",error="native SDK header is missing, linked or not a bounded regular file: cstdint")
        path_header.symlink_to(saved_header)
        run("header-link",error="native SDK header is missing, linked or not a bounded regular file: cstdint")
        path_header.unlink();saved_header.rename(path_header)
        wrong=json.loads(data);wrong["files"]["sysroot/usr/include/cstdint"]["kind"]="native-driver"
        meta.write_text(json.dumps(wrong))
        run("header-kind-mismatch",error="native SDK component kind mismatch: sysroot/usr/include/cstdint")
        meta.write_bytes(data)
        assert run("valid-recovery")==first
    (evidence/"observations.json").write_text(json.dumps(results,ensure_ascii=False,indent=2)+"\n")
    print("NATIVE_SDK_DISCOVERY_PATHS_CLI_PASS cases="+str(len(results)))
if __name__=="__main__":
    main()
