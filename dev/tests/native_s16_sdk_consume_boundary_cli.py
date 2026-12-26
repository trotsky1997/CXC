#!/usr/bin/env python3
"""Actual installed SDK closed header search and safe output boundaries."""
import argparse
import json
from pathlib import Path
import subprocess
import tempfile
import sys
p=argparse.ArgumentParser()
p.add_argument("--sdk",required=True,type=Path)
a=p.parse_args();root=a.sdk.resolve();driver=root/"bin/cxc"
with tempfile.TemporaryDirectory(prefix="cxc-s16-consume-") as temp:
    d=Path(temp);base=[str(driver),"--backend=native","--compile-device=cpu","--sysroot="+str(root/"sysroot")]
    def fail(args,fragment):
        q=subprocess.run([str(x) for x in args],capture_output=True,text=True,timeout=60)
        assert q.returncode!=0 and fragment in q.stderr,(args,q.returncode,q.stderr)
    good=d/"good.cpp";good.write_text('#include <stdint.h>\nint main(){int32_t n=42;return n;}\n')
    artifact=d/"reject.o"
    for name in ("vector","../include/stdint.h"):
        src=d/"bad.cpp";src.write_text("#include <"+name+">\nint main(){return 0;}\n")
        fail(base+["-c",src,"-o",artifact],"include file not found");assert not artifact.exists()
    fail(base+["-isystem","/usr/include","-c",good,"-o",artifact],"external system include directory")
    assert not artifact.exists()
    header=root/"sysroot/usr/include/stdint.h";prior=header.read_bytes()
    fail(base+["-c",good,"-o",header],"SDK installation cannot be a build output")
    assert header.read_bytes()==prior
    fail([driver,"--backend=native","--compile-device=cpu","--sysroot="+str(d/"missing/sysroot"),"-c",good,"-o",artifact],"Native SDK discovery")
    assert not artifact.exists()
    installer=Path(__file__).resolve().parents[2]/"sdk/install_native_minimal.py"
    manifest=root/"share/cxc/sdk.json";previous=manifest.read_bytes()
    install=[sys.executable,installer,"--compiler",driver]
    for destination,target,message in [(root,"linux-x64","SDK root already exists"),
        (d/"unsupported-sdk","windows-x64-gnu","unsupported Native SDK target")]:
        r=subprocess.run([str(x) for x in install+["--root",destination,"--target",target,"--json"]],capture_output=True,text=True,timeout=30)
        assert r.returncode==2 and not r.stdout and message in r.stderr,(r.returncode,r.stdout,r.stderr)
    assert manifest.read_bytes()==previous and not (d/"unsupported-sdk").exists()
    print("S16_NATIVE_SDK_CONSUME_BOUNDARY_PASS")
