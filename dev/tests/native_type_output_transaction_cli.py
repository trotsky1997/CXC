#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual Native PA6 public type dump and staged publication safety."""
import argparse
import os
import subprocess
import tempfile
from pathlib import Path

p=argparse.ArgumentParser()
p.add_argument("--compiler",type=Path,required=True)
a=p.parse_args()
cxc=str(a.compiler.resolve(strict=True))
with tempfile.TemporaryDirectory() as temp:
    root=Path(temp)
    source=root/"good.cpp"
    source.write_bytes((Path(__file__).resolve().parent/"fixtures/native_type_lookup_identity/types.cpp").read_bytes())
    def run(*args):
        r=subprocess.run([cxc,"emit","types","--backend=native","-std=c++23",*map(str,args)],cwd=root,
                         text=True,capture_output=True,timeout=60)
        return r
    output=root/"good.types"
    r=run(source,"-o",output)
    assert r.returncode==0,r.stderr
    text=output.read_text()
    for row in ("type-alias Alias int","type-alias Ptr pointer to const int",
                "type-alias Arr array of 4 const int","variable first int","variable joined int"):
        assert row in text,(row,text)
    repeat=root/"repeat.types"
    assert run(source,source,"-o",repeat).returncode==0
    twice=repeat.read_text()
    assert twice.count("type-alias Alias int")==2 and twice.count("start translation unit")==2
    # Failure from actual semantic lookup, not merely invalid token input.
    bad=root/"bad.cpp";bad.write_text("namespace N {}\nN::MissingType value;\n")
    before=output.read_bytes()
    r=run(source,bad,"-o",output)
    assert r.returncode!=0 and "bad.cpp:2:" in r.stderr,r.stderr
    assert output.read_bytes()==before
    absent=root/"absent.types"
    assert run(source,bad,"-o",absent).returncode!=0 and not absent.exists()
    original=source.read_bytes()
    assert run(source,"-o",source).returncode!=0 and source.read_bytes()==original
    hard=root/"hard.types";os.link(source,hard)
    assert run(source,"-o",hard).returncode!=0 and source.read_bytes()==original
    header=root/"chosen.hpp";header.write_text("using Chosen = int;\n")
    inc=root/"header-user.cpp";inc.write_text('#include "chosen.hpp"\nChosen number;\n')
    header_original=header.read_bytes()
    assert run(inc,"-o",header).returncode!=0 and header.read_bytes()==header_original
    symlink=root/"symlink.types";symlink.symlink_to(output)
    assert run(source,"-o",symlink).returncode!=0 and output.read_bytes()==before
    assert not list(root.glob(".cxc-output-*"))
    print("Actual Native PA6 deterministic typed output and late semantic failure/source/header/hardlink/symlink protection PASS")
