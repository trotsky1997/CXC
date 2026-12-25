#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual native source entity versus emitted CFG coverage; not source counts."""
import argparse
import json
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
    def run(*args):
        start=time.monotonic_ns()
        r=subprocess.run([cxc,*map(str,args)],cwd=root,text=True,capture_output=True,timeout=60)
        print(f"elapsed_ms={(time.monotonic_ns()-start)/1e6:.3f} rc={r.returncode} {r.stderr}",end="")
        return r
    def compile_case(name,source,expected=None):
        src=root/(name+".cpp");src.write_text(source)
        obj=root/(name+".o");report=root/(name+".jsonl")
        r=run("--backend=native","--compile-device=cpu","-std=c++23","--strict",
              "-c",src,"-o",obj,f"--safety-report={report}")
        records=[json.loads(line) for line in report.read_text().splitlines()]
        assert records[0]["scope"]=="native-language-edition-scope-v1",records
        summary=records[-1]
        print(summary)
        if expected:
            runtime,source_count,constant_only=expected
            assert r.returncode==0 and obj.read_bytes()[:4]==b"\x7fELF",r.stderr
            assert summary["accepted"] and summary["functions"]==summary["initializedFunctions"]==runtime,summary
            assert summary["sourceFunctionsChecked"]==source_count and summary["constantOnlyFunctions"]==constant_only,summary
            exe=root/(name+".out")
            link=run("--backend=native","--compile-device=cpu","--linker=cxclinker",obj,"-o",exe)
            assert link.returncode==0,link.stderr
            real=subprocess.run([exe],cwd=root,timeout=10)
            assert real.returncode==42,real
        else:
            assert r.returncode!=0 and not obj.exists() and not summary["accepted"],(r.stderr,summary)
            assert any(x.get("code")=="CXN0001" and "no constant call witness" in x.get("message","") for x in records),records
    prefix="constexpr int identity(int x){return x;}\n"
    compile_case("constant-only",prefix+"int main(){constexpr int value=identity(42);return value;}\n",(1,2,1))
    compile_case("mixed-runtime",prefix+"int main(){constexpr int value=identity(42);int local=value;return identity(local);}\n",(2,2,0))
    compile_case("no-witness","constexpr int unused(){return 7;}\nint main(){return 42;}\n")
    print("Actual constexpr-only, mixed runtime and unwitnessed omitted definition: PASS")
