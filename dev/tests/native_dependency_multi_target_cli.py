# SPDX-License-Identifier: Apache-2.0
"""Actual native CXC multiple quoted dependency targets and GNU Make consumption."""
import argparse
import os
from pathlib import Path
import subprocess
import time
from tempfile import TemporaryDirectory

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler",type=Path,required=True)
    args=parser.parse_args()
    compiler=str(args.compiler.resolve(strict=True))
    with TemporaryDirectory(prefix="cxc-dep-targets-") as tmp:
        root=Path(tmp)
        source=root/"main.cpp"
        header=root/"generated dir"/"feature #$.hpp"
        header.parent.mkdir()
        header.write_text("inline constexpr int value=7;\n")
        source.write_text('#include "generated dir/feature #$.hpp"\nint f(){return value;}\n')
        extra=root/"unrelated.hpp"
        extra.write_text("inline constexpr int extra=9;\n")
        profile=[compiler,"--backend=native","--compile-device=cpu","--target=linux"]
        def cxc(*flags,ok=True):
            proc=subprocess.run(profile+list(flags),cwd=root,capture_output=True,text=True,timeout=30)
            print("CXC",flags,proc.returncode,repr(proc.stdout),repr(proc.stderr),flush=True)
            assert (proc.returncode==0)==ok
            return proc
        quote=r"target\ \#$$.o"
        quoted_header=r"generated\ dir/feature\ \#$$.hpp"
        dep=root/"actual.d"
        before={p.name for p in root.iterdir()}
        cxc("-M","-MF","actual.d","-MT","first.o","-MT","second.o","-MQ","target #$.o","-MP","main.cpp")
        assert {p.name for p in root.iterdir()}==before|{"actual.d"}
        raw=dep.read_text()
        print("actual Make depfile",repr(raw),flush=True)
        joined=raw.replace("\\\n"," ")
        assert joined.splitlines()[0].startswith("first.o second.o "+quote+":")
        assert "main.cpp" in joined and quoted_header in joined
        assert any(line.endswith(quoted_header+":") for line in joined.splitlines()[1:])
        # GCC-style single -MT argument can likewise specify multiple targets.
        alternate=cxc("-M","-MT","first.o second.o","-MQ","target #$.o","-MP","main.cpp")
        assert alternate.stdout==raw
        # Consume the actual compiler-owned depfile, not a reconstructed rule.
        # The independent Makefile only provides a harmless recipe for each
        # explicit target; -q never executes it. Timestamps model dependency
        # correctness, not elapsed performance or a build baseline.
        (root/"consumer.mk").write_text("first.o second.o "+quote+":\n\t@:\n")
        targets=("first.o","second.o","target #$.o")
        old=int(time.time())-3600
        def stamp(path,seconds):
            os.utime(path,(seconds,seconds))
        for target in targets:
            path=root/target
            path.write_text("owned fixture target\n")
            stamp(path,old+100)
        for path in (source,header,extra):
            stamp(path,old)
        def make_questions(expected,label):
            for target in targets:
                actual=subprocess.run(["make","-rR","--no-print-directory","-q","-f","consumer.mk","-f","actual.d","--",target],
                    cwd=root,capture_output=True,text=True,timeout=20)
                print("actual GNU Make -q",label,target,actual.returncode,repr(actual.stderr),flush=True)
                assert actual.returncode==expected,(label,target,actual.stderr)
        make_questions(0,"fresh targets")
        stamp(extra,old+200)
        make_questions(0,"unrelated newer header")
        stamp(header,old+200)
        make_questions(1,"included header newer")
        header.unlink()
        make_questions(1,"removed included header phony prerequisite")
        # Native dependency mode rejects malformed target option, no depfile.
        fail=cxc("-M","-MF","never.d","-MT","","main.cpp",ok=False)
        assert "empty dependency target" in fail.stderr and not (root/"never.d").exists()
        # Explicit empty quoted target must also reject and not write anything.
        fail=cxc("-M","-MF","never.d","-MQ","","main.cpp",ok=False)
        assert "empty dependency target" in fail.stderr and not (root/"never.d").exists()
        assert not (root/"main.o").exists()
        print("NATIVE_DEPENDENCY_MULTI_TARGET_PASS")
if __name__=="__main__":
    main()
