# SPDX-License-Identifier: Apache-2.0
"""P0892R2 standard feature-test macro, independent of SDK headers."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

ENABLED="""
#if !defined(__cpp_conditional_explicit) || __cpp_conditional_explicit != 201806L
#error wrong conditional explicit feature macro
#endif
#if __cpp_concepts != 201907L
#error unrelated Concepts capability changed
#endif
struct C{explicit(false) constexpr C(int){}};
struct E{explicit(true) constexpr E(int){}};
static_assert(__is_convertible(int,C));
static_assert(!__is_convertible(int,E));
"""
DISABLED="""
#ifdef __cpp_conditional_explicit
#error conditional explicit macro advertised before C++20
#endif
int x=3;
"""
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--compiler',required=True,type=Path)
    a=p.parse_args()
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux']
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        for standard,extension,contents in [
            ('c++17','.cpp',DISABLED),('c17','.c',DISABLED),
            ('c++20','.cpp',ENABLED),('c++23','.cpp',ENABLED),('c++29','.cpp',ENABLED)]:
            src=d/('feature'+extension)
            src.write_text(contents,encoding='ascii')
            r=subprocess.run(profile+['-std='+standard,'-c',str(src),'-o',str(d/'feature.o')],
                             capture_output=True,text=True,timeout=120)
            assert r.returncode==0,(standard,r.stderr)
        print('CONDITIONAL_EXPLICIT_MACRO_PASS')
if __name__=='__main__':
    main()
