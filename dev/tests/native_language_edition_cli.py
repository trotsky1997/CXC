#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual edition-specific selected use, diagnostic messages, AST and Native ELF."""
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
        t=time.monotonic_ns()
        r=subprocess.run([cxc,*map(str,args)],cwd=root,text=True,capture_output=True,timeout=60)
        print(f"elapsed_ms={(time.monotonic_ns()-t)/1e6:.3f} rc={r.returncode} {r.stderr}",end="")
        return r
    src=root/"live.cpp"
    src.write_bytes((Path(__file__).resolve().parent/"fixtures/native_language_edition/deleted.cpp").read_bytes())
    for edition in (26,29):
        ast=root/f"live-{edition}.ast"
        r=run("emit","ast","--backend=native",f"-std=c++{edition}",src,"-o",ast)
        assert r.returncode==0 and "deleted-reason" in ast.read_text(),r.stderr
        obj=root/f"live-{edition}.o";report=root/f"live-{edition}.jsonl"
        r=run("--backend=native","--compile-device=cpu",f"-std=c++{edition}","--strict","-c",src,"-o",obj,f"--safety-report={report}")
        assert r.returncode==0 and obj.read_bytes()[:4]==b"\x7fELF",r.stderr
        rows=[json.loads(x) for x in report.read_text().splitlines()]
        assert rows[0]["cxxEdition"]==edition and rows[-1]["editionFeatureChecks"]>0 and rows[-1]["accepted"],rows
        exe=root/f"live-{edition}"
        assert run("--backend=native","--compile-device=cpu","--linker=cxclinker",obj,"-o",exe).returncode==0
        assert subprocess.run([exe],cwd=root,timeout=10).returncode==42
    negatives=[
        ("old-reason",23,src.read_text(),"a deleted function reason requires C++26",2),
        ("selected-deleted",26,src.read_text().replace("select(42)","select(42u)"),"use of a deleted function: choose signed input",3),
        ("template-deleted",26,'template<class T> int removed(T)=delete("template blocked");\nint main(){return removed(2);}\n',"use of a deleted function: template blocked",2),
        ("encoded-reason",26,'int removed()=delete(u8"invalid");\n',"deleted function reason requires an unevaluated ordinary string",1),
        ("numeric-reason",26,'int removed()=delete("\\x41");\n',"deleted function reason requires an unevaluated ordinary string",1),
        ("nonliteral-reason",26,'int removed()=delete(42);\n',"deleted function reason requires an unevaluated ordinary string",1),
        ("generic-reason",26,'int removed()=delete("line\\ncontrol");\nint main(){return removed();}\n',"use of a deleted function: line\\x0acontrol",2),
    ]
    for name,edition,source,message,line in negatives:
        bad=root/(name+".cpp");bad.write_text(source)
        out=root/(name+".sema");out.write_text("prior artifact\n")
        r=run("emit","semantics","--backend=native","--stats",f"-std=c++{edition}",bad,"-o",out)
        assert r.returncode!=0 and message in r.stderr and f"{bad}:{line}:" in r.stderr,(name,r.stderr)
        assert out.read_text()=="prior artifact\n"
        obj=root/(name+".o")
        r=run("--backend=native",f"-std=c++{edition}","--strict","-c",bad,"-o",obj)
        assert r.returncode!=0 and not obj.exists() and message in r.stderr,(name,r.stderr)
    print("Actual Native C++26/29 reasoned deleted selection, edition and unsafe rejection PASS")
