#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual constant evaluator output transaction, immediate/overflow/step rejection."""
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
    src=root/"evidence.cpp"
    src.write_bytes((Path(__file__).resolve().parent/"fixtures/native_constant_eval/evidence.cpp").read_bytes())
    def run(*args):
        start=time.monotonic_ns()
        r=subprocess.run([cxc,"emit","semantics","--backend=native","--stats","-std=c++23",*map(str,args)],
                         cwd=root,text=True,capture_output=True,timeout=60)
        print(f"elapsed_ms={(time.monotonic_ns()-start)/1e6:.3f} rc={r.returncode}\n{r.stderr}",end="")
        return r
    out=root/"evidence.sema"
    r=run(src,"-o",out)
    assert r.returncode==0,r.stderr
    before=out.read_bytes()
    stats=next(line for line in r.stderr.splitlines() if line.startswith("cppgm semantics "))
    c={k:int(v) for k,v in re.findall(r"(\w+)=(\d+)",stats)}
    assert c["constant_call_proof_sites"]>=5 and c["constant_call_proof_observations"]>=6,c
    assert c["constant_steps"]==c["constant_steps_executed"]+c["constant_steps_reused"]+c["constant_steps_forced"],c
    assert c["constant_memo_requests"]==c["constant_memo_hits"]+c["constant_memo_misses"],c
    bad=root/"bad.cpp"
    negatives=[
        ("constexpr int bad = 2147483647 + 1;\n","bad.cpp:1:21: an arithmetic operation with an undefined result"),
        ("constexpr int bad = 10/0;\n","bad.cpp:1:21: an arithmetic operation with an undefined result"),
        ("consteval int fixed(int x){return x;}\nint runtime(int x){return fixed(x);}\n","bad.cpp:2:27: an immediate invocation is not a constant expression"),
    ]
    for i,(source,message) in enumerate(negatives):
        bad.write_text(source)
        r=run(src,bad,"-o",out)
        assert r.returncode!=0 and "bad.cpp:" in r.stderr and message in r.stderr,r.stderr
        assert out.read_bytes()==before
        missing=root/f"missing-{i}.sema"
        r=run(bad,"-o",missing)
        assert r.returncode!=0 and not missing.exists()
    deep=root/"step.cpp"
    deep.write_text("constexpr int sum(int n){int s=0;while(n){s+=n;--n;}return s;}\nconstexpr int answer=sum(50);\n")
    absent=root/"step.sema"
    r=run("-fconstexpr-ops-limit=64",deep,"-o",absent)
    assert r.returncode!=0 and "constant evaluation exceeds its step budget" in r.stderr and not absent.exists(),r.stderr
    assert not list(root.glob(".cxc-output-*"))
    print("Actual Native constant proof work and unsafe/immediate/step output transaction PASS")
