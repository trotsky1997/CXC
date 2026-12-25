#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual CXCfronted semantics output and transactional rejection."""
import argparse
import os
from pathlib import Path
import subprocess
import tempfile

p=argparse.ArgumentParser()
p.add_argument("--compiler",type=Path,required=True)
a=p.parse_args()
cxc=str(a.compiler.resolve(strict=True))
with tempfile.TemporaryDirectory() as temp:
    root=Path(temp)
    source=root/"good.cpp"
    source.write_bytes((Path(__file__).resolve().parent/"fixtures/native_conversion_overload/choose.cpp").read_bytes())
    def run(*args):
        return subprocess.run([cxc,"emit","semantics","--backend=native","-std=c++23",*map(str,args)],
                              cwd=root,text=True,capture_output=True,timeout=60)
    output=root/"good.semantics"
    r=run(source,"--stats","-o",output)
    assert r.returncode==0,r.stderr
    text=output.read_text()
    assert text.count("callee choose function of (int) returning int")==3,text
    assert text.count("callee choose function of (unsigned int) returning int")==1,text
    for metric in ("overload_candidates=12","overload_viable=12","conversion_sequences=12",
                   "overload_comparisons=16","conversion_rank_comparisons=16"):
        assert metric in r.stderr,r.stderr
    both=root/"both.semantics"
    assert run(source,source,"-o",both).returncode==0
    assert both.read_text().count("end translation unit")==2
    bad=root/"bad.cpp"
    bad.write_text("int pick(int, long);\nint pick(long, int);\nint f(){return pick(1,1);}\n")
    preserved=output.read_bytes()
    r=run(source,bad,"-o",output)
    assert r.returncode!=0 and "bad.cpp:3:" in r.stderr and "ambiguous" in r.stderr,r.stderr
    assert output.read_bytes()==preserved
    absent=root/"absent.semantics"
    r=run(source,bad,"-o",absent)
    assert r.returncode!=0 and not absent.exists()
    original=source.read_bytes()
    assert run(source,"-o",source).returncode!=0 and source.read_bytes()==original
    hard=root/"hard.semantics";os.link(source,hard)
    assert run(source,"-o",hard).returncode!=0 and source.read_bytes()==original
    header=root/"chosen.hpp";header.write_text("int selected(int);\n")
    inc=root/"included.cpp";inc.write_text('#include "chosen.hpp"\nint use(){return selected(1);}\n')
    hbytes=header.read_bytes()
    assert run(inc,"-o",header).returncode!=0 and header.read_bytes()==hbytes
    symlink=root/"symlink.semantics";symlink.symlink_to(output)
    assert run(source,"-o",symlink).returncode!=0 and output.read_bytes()==preserved
    assert not list(root.glob(".cxc-output-*"))
    print("Actual CXCfronted selected calls/sequence counters and atomic semantics output/rejection PASS")
