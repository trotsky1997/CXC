#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual typed constraint/specialization producer and late ambiguity transaction."""
import argparse
import re
import subprocess
import tempfile
import time
from pathlib import Path
p=argparse.ArgumentParser()
p.add_argument("--compiler",type=Path,required=True)
a=p.parse_args()
cxc=str(a.compiler.resolve(strict=True))
with tempfile.TemporaryDirectory() as d:
    root=Path(d)
    src=root/"selection.cpp"
    src.write_bytes((Path(__file__).resolve().parent/"fixtures/native_constraint_selection/selection.cpp").read_bytes())
    def run(*args):
        start=time.monotonic_ns()
        r=subprocess.run([cxc,"emit","semantics","--backend=native","--stats","-std=c++23",*map(str,args)],
                         cwd=root,text=True,capture_output=True,timeout=60)
        print(f"elapsed_ms={(time.monotonic_ns()-start)/1e6:.3f} rc={r.returncode}\n{r.stderr}",end="")
        return r
    out=root/"selection.sema"
    r=run(src,"-o",out)
    assert r.returncode==0,r.stderr
    assert "callee select function of (int) returning int" in out.read_text()
    assert "callee select function of (bool) returning bool" in out.read_text()
    assert "callee chosen function of (int) returning int" in out.read_text()
    stats=next(line for line in r.stderr.splitlines() if line.startswith("cppgm semantics "))
    counts={k:int(v) for k,v in re.findall(r"(\w+)=(\d+)",stats)}
    assert counts["constraint_predicate_requests"]==counts["constraint_predicate_hits"]+counts["constraint_predicate_evaluations"]
    assert counts["constraint_subsumption_evaluations"]>0 and counts["partial_selections"]==2
    before=out.read_bytes()
    bad=root/"bad.cpp"
    bad.write_text("template<class T,class U> struct X { using type=int; };\n"
                   "template<class T,class U> struct X<T*,U> { using type=int; };\n"
                   "template<class T,class U> struct X<T,U*> { using type=bool; };\n"
                   "using Broken = X<int*,int*>::type;\n")
    r=run(src,bad,"-o",out)
    assert r.returncode!=0 and "bad.cpp:4:" in r.stderr and "several partial specializations" in r.stderr,r.stderr
    assert out.read_bytes()==before
    missing=root/"missing.sema"
    r=run(bad,"-o",missing)
    assert r.returncode!=0 and not missing.exists()
    assert not list(root.glob(".cxc-output-*"))
    print("Actual Native constraint and class specialization selection, precise ambiguity and transactional failure PASS")
