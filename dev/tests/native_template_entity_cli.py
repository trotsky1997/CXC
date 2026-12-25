#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Real Native template semantic facts and failed-substitution output boundary."""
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
    src=root/"entities.cpp"
    src.write_bytes((Path(__file__).resolve().parent/"fixtures/native_template_entity/entities.cpp").read_bytes())
    def run(*args):
        start=time.monotonic_ns()
        result=subprocess.run([cxc,"emit","semantics","--backend=native","--stats","-std=c++23",*map(str,args)],
                              cwd=root,capture_output=True,text=True,timeout=60)
        print(f"elapsed_ms={(time.monotonic_ns()-start)/1e6:.3f} rc={result.returncode}\n{result.stderr}",end="")
        return result
    out=root/"entities.sema"
    r=run(src,"-o",out)
    assert r.returncode==0,r.stderr
    dump=out.read_text()
    # Actual selected calls include int and bool; repeated instantiation
    # is proved by canonical unit identity and ordinary producer counts.
    for name in ("identity","literal","first","again","flags","number","number_again"):
        assert name in dump,(name,dump)
    stats=next(line for line in r.stderr.splitlines() if line.startswith("cppgm semantics "))
    counters={k:int(v) for k,v in re.findall(r"(\w+)=(\d+)",stats)}
    assert counters["function_template_entities"]==3 and counters["instantiated_functions"]==3,counters
    assert counters["function_template_requests"]==counters["function_template_hits"]+3,counters
    assert counters["function_template_hits"]>=2 and counters["class_template_hits"]>=1,counters
    assert counters["class_template_requests"]==counters["class_template_hits"]+counters["class_template_entities"],counters
    assert counters["template_depth_peak"]>=1,counters
    before=out.read_bytes()
    bad=root/"bad.cpp"
    bad.write_text("template<class T> T identity(T t){return t;}\nint bad(){return identity<int,int>(1);}\n")
    r=run(src,bad,"-o",out)
    assert r.returncode!=0 and "bad.cpp:2:" in r.stderr,r.stderr
    assert out.read_bytes()==before
    absent=root/"absent.sema"
    r=run(bad,"-o",absent)
    assert r.returncode!=0 and not absent.exists()
    assert not list(root.glob(".cxc-output-*"))
    print("Actual Native canonical class/function template instances and atomic failure PASS")
