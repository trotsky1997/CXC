# SPDX-License-Identifier: Apache-2.0
"""Actual native CXC ordered command-line forced includes and dependencies."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True)
    a=p.parse_args()
    compiler=str(a.compiler.resolve(strict=True))
    with TemporaryDirectory(prefix="cxc-forced-headers-") as tmp:
        root=Path(tmp)
        def write(name,text):
            dest=root/name
            dest.parent.mkdir(parents=True,exist_ok=True)
            dest.write_text(text)
        write("src/main.cpp","""static_assert(COMBINED == EXPECT);
int forced_result() { return COMBINED; }
""")
        write("first.h","""#if VALUE != 13
#error VALUE not finalized before forced header
#endif
#if PICK
#include "selected-one.h"
#else
#include "selected-two.h"
#endif
#define FIRST_RESULT (VALUE + LEAF)
""")
        write("second.h","""#ifndef FIRST_RESULT
#error first forced header must precede second
#endif
#define COMBINED FIRST_RESULT
""")
        write("selected-one.h","#define LEAF 5\n")
        write("selected-two.h","#define LEAF 9\n")
        write("src/first.h","#error incorrect source-directory forced include\n")
        write("fallback/first.h","#error incorrect fallback include\n")
        profile=[compiler,"--backend=native","--compile-device=cpu","--target=linux","-std=c++23","-Ifallback"]
        def run(*flags,ok=True):
            proc=subprocess.run(profile+list(flags),cwd=root,capture_output=True,text=True,timeout=30)
            print("actual CXC",flags,proc.returncode,repr(proc.stdout),repr(proc.stderr),flush=True)
            assert (proc.returncode==0)==ok
            return proc
        def options(pick):
            # Deliberately interleave -D/-U and -include to verify ordering.
            return ("-DVALUE=3","-include","first.h","-UVALUE","-include","second.h",
                    "-DVALUE=13",f"-DPICK={pick}",f"-DEXPECT={18 if pick else 22}")
        def rule(raw,target,leaf):
            print("actual dependencies",repr(raw),flush=True)
            normalized=raw.replace("\\\n"," ").strip()
            assert normalized.startswith(target+":")
            paths=[(root/x).resolve().relative_to(root).as_posix()
                   for x in normalized[len(target)+1:].split()]
            assert len(paths)==len(set(paths)) and set(paths)=={"src/main.cpp","first.h","second.h",leaf},paths
            assert paths.index("first.h")<paths.index(leaf)<paths.index("second.h"),paths
        positive=options(1)
        before={p.name for p in root.iterdir()}
        run(*positive,"-M","-MF","forced-one.d","src/main.cpp")
        assert {p.name for p in root.iterdir()}==before|{"forced-one.d"}
        rule((root/"forced-one.d").read_text(),"main.o","selected-one.h")
        # Real semantic and object compilation consume the forced macro values.
        run(*positive,"-fsyntax-only","src/main.cpp")
        run(*positive,"-MMD","-MF","actual.d","-c","-o","actual.o","src/main.cpp")
        rule((root/"actual.d").read_text(),"actual.o","selected-one.h")
        assert (root/"actual.o").read_bytes()[:4]==b"\x7fELF"
        changed=options(0)
        rule(run(*changed,"-M","src/main.cpp").stdout,"main.o","selected-two.h")
        run(*changed,"-fsyntax-only","src/main.cpp")
        # Real wrong order triggers the explicit preprocessing check, with no usable output.
        reversed_options=("-DVALUE=13","-DPICK=1","-DEXPECT=18","-include","second.h","-include","first.h")
        bad=run(*reversed_options,"-M","-MF","wrong.d","src/main.cpp",ok=False)
        assert "first forced header must precede second" in bad.stderr
        assert not (root/"wrong.d").exists() or not (root/"wrong.d").read_text().strip()
        bad=run("-include","absent.h","-M","-MF","absent.d","src/main.cpp",ok=False)
        assert "include file not found" in bad.stderr
        assert not (root/"absent.d").exists() or not (root/"absent.d").read_text().strip()
        bad=run("src/main.cpp","-include",ok=False)
        assert "missing value for -include" in bad.stderr
        assert not (root/"main.o").exists()
        print("NATIVE_DEPENDENCY_FORCED_INCLUDE_PASS")
if __name__=="__main__":
    main()
