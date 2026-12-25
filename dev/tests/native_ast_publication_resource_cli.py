#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""S02-r2 genuine public AST alias, atomic file publication and bounded multi-TU resources."""
import argparse
from pathlib import Path
import os, subprocess, tempfile

p=argparse.ArgumentParser()
p.add_argument("--compiler",required=True,type=Path)
a=p.parse_args()
compiler=a.compiler.resolve()
with tempfile.TemporaryDirectory() as d:
    root=Path(d)
    src=root/"unit.cpp"; src.write_text('#include "input.hpp"\nint a = NUMBER;\n')
    header=root/"input.hpp"; header.write_text("#define NUMBER 42\n")
    bad=root/"bad.cpp";bad.write_text("int broken( ;\n")
    common=[compiler,"emit","ast","--backend=native","-std=c++23"]
    def run(files,output,good=True,bounded=False,file_budget=False):
        kwargs={}
        if (bounded or file_budget) and os.name=="posix":
            import resource
            def constrain():
                if bounded:
                    budget=256*1024*1024
                    resource.setrlimit(resource.RLIMIT_AS,(budget,budget))
                if file_budget:
                    # Ask the OS to return EFBIG instead of terminating at
                    # the real output-file budget, so cleanup is exercised.
                    import signal
                    signal.signal(signal.SIGXFSZ, signal.SIG_IGN)
                    resource.setrlimit(resource.RLIMIT_FSIZE,(4096,4096))
            kwargs["preexec_fn"]=constrain
        proc=subprocess.run([*common,*files,"-o",output],cwd=root,capture_output=True,text=True,timeout=120,**kwargs)
        assert (proc.returncode==0)==good,(proc.returncode,proc.stderr)
        assert proc.returncode!=70 and (proc.returncode==0 or "ERROR:" in proc.stderr)
        assert not list(root.glob(".cxc-output-*")), "unpublished staging was not removed"
        return proc
    for dest in (src, header):
        original=dest.read_bytes();r=run([src],dest,False)
        assert dest.read_bytes()==original and "aliases" in r.stderr
    if os.name=="posix":
        hard=root/"hard.cpp";os.link(src,hard)
        r=run([src],hard,False)
        assert "aliases" in r.stderr and hard.read_bytes()==src.read_bytes()
        link=root/"sym.ast";link.symlink_to(header)
        original=header.read_bytes()
        run([src],link,False)
        assert link.is_symlink() and header.read_bytes()==original
    original=root/"published.ast";original.write_text("previous")
    run([src,bad],original,False);assert original.read_text()=="previous"
    absent=root/"absent.ast";run([src,bad],absent,False);assert not absent.exists()
    run([src],original);assert original.read_text().startswith("1 translation units\n")
    # A meaningful fixed resource envelope, not a relative benchmark.
    # AST owners are released per unit; 48 real inputs produce each tree in full.
    bulk=root/"bulk.cpp"
    bulk.write_text("".join(f"struct S{i} {{ int a; int b; }};\n" for i in range(2000)))
    count=48
    if os.name=="posix":
        preserved=original.read_bytes()
        limited=run([bulk],original,False,file_budget=True)
        assert original.read_bytes()==preserved and "staged AST" in limited.stderr
    output=root/"bulk.ast";run([bulk]*count,output,bounded=True)
    with output.open() as text:
        assert text.readline()==f"{count} translation units\n"
        ends=0; classes=0
        for line in text:
            ends += line=="end translation unit\n"
            classes += line.startswith("  class-specifier S")
        assert ends==count and classes==count*2000,(ends,classes)
    print(f"AST_OUTPUT_RESOURCE_PASS {count} TUs {classes} class nodes {output.stat().st_size} output bytes address-space budget=256MiB")
