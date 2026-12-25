#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual canonical Native source->LowIR and standalone reader publication."""
import argparse
import subprocess
import tempfile
import time
from pathlib import Path
p=argparse.ArgumentParser()
p.add_argument("--compiler",type=Path,required=True)
p.add_argument("--lowir",type=Path,required=True)
a=p.parse_args()
cxc=str(a.compiler.resolve(strict=True))
lowir=str(a.lowir.resolve(strict=True))
with tempfile.TemporaryDirectory() as tmp:
    root=Path(tmp)
    def run(*args):
        t=time.monotonic_ns()
        r=subprocess.run(list(map(str,args)),cwd=root,text=True,capture_output=True,timeout=60)
        print(f"elapsed_ms={(time.monotonic_ns()-t)/1e6:.3f} rc={r.returncode} {r.stderr}",end="")
        return r
    hdr=root/"value.hpp";hdr.write_text("using Scalar=int;\n")
    src=root/"main.cpp"
    src.write_text('#include "value.hpp"\nint main(){Scalar value=0;if(true)value=42;return value;}\n')
    bad=root/"bad.cpp";bad.write_text("int broken(){return missing;}\n")
    out=root/"main.lowir"
    base=[cxc,"emit","lowir","--backend=native","-std=c++23","-nostdinc","--stats","-O0"]
    r=run(*base,src,"-o",out)
    assert r.returncode==0 and out.is_file() and b"function" in out.read_bytes(),r.stderr
    old=out.read_bytes()
    r=run(*base,src,bad,"-o",out)
    assert r.returncode!=0 and "bad.cpp:1:" in r.stderr and out.read_bytes()==old,r.stderr
    fresh=root/"missing.lowir"
    assert run(*base,bad,"-o",fresh).returncode!=0 and not fresh.exists()
    for alias in (src,hdr):
        body=alias.read_bytes()
        r=run(*base,src,"-o",alias)
        assert r.returncode!=0 and "aliases" in r.stderr and alias.read_bytes()==body,r.stderr
    roundtrip=root/"roundtrip.lowir"
    r=run(lowir,"--stats",out,"-o",roundtrip)
    assert r.returncode==0 and roundtrip.is_file() and roundtrip.read_bytes()==old,r.stderr
    r=run(lowir,out,"-o",out)
    assert r.returncode!=0 and "aliases input" in r.stderr and out.read_bytes()==old,r.stderr
    malformed=root/"broken.lowir";malformed.write_text("not_lowir\n")
    r=run(lowir,malformed,"-o",roundtrip)
    assert r.returncode!=0 and roundtrip.read_bytes()==old,r.stderr
    assert not list(root.glob(".cxc-output-*"))
    print("Actual canonical Native LowIR and reader transactional source/header alias/rejection PASS")
