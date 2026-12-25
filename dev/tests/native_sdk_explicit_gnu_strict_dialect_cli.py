# SPDX-License-Identifier: Apache-2.0
"""Run explicit GNU and strict dialect controls, separate from legacy default."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--compiler',required=True,type=Path)
    p.add_argument('--elf-host-linker',required=True,type=Path)
    p.add_argument('--cxx-include',required=True,type=Path)
    p.add_argument('--target-include',required=True,type=Path)
    p.add_argument('--include',action='append',default=[],type=Path)
    p.add_argument('--sdk-lib',required=True,type=Path)
    p.add_argument('--fixture',type=Path,default=Path(__file__).resolve().parents[2]/'pa32/tests/link/600-hosted-gnu-dialect-macros.t.1')
    args=p.parse_args()
    if not (args.cxx_include/'type_traits').is_file() or not (args.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <type_traits> and target c++config.h required')
    if not (args.sdk_lib/'libstdc++.so').is_file():
        p.error('actual packaged SDK libstdc++.so required')
    if not args.fixture.is_file():
        p.error('original PA32 gnu-dialect-macros source required')
    profile=[str(args.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-D_POSIX_C_SOURCE=200809L','-I'+str(args.cxx_include.resolve()),
             '-I'+str(args.target_include.resolve()),*('-I'+str(x.resolve()) for x in args.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        source=d/'original.cpp'
        # Preserve original source byte-for-byte; explicit GNU mode is a distinct invocation.
        source.write_bytes(args.fixture.read_bytes())
        obj=d/'original.o'
        r=subprocess.run(profile+['-std=gnu++23','-c',str(source),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        exe=d/'original'
        subprocess.run([str(args.elf_host_linker.resolve()),str(obj),'-L'+str(args.sdk_lib.resolve()),
                        '-Wl,-rpath,'+str(args.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        r=subprocess.run([str(exe)],capture_output=True,text=True,timeout=30)
        assert (r.returncode,r.stdout)==(0,''),(r.returncode,r.stdout,r.stderr)
        # Do not let the original conditional libstdc++ assertion be vacuous.
        source.write_text('''#include <type_traits>
#ifndef __GLIBCXX__
#error expected packaged GNU library
#endif
#ifdef __STRICT_ANSI__
#error unexpected strict dialect
#endif
static_assert(std::is_integral<__int128>::value);
static_assert(std::is_integral<unsigned __int128>::value);
static_assert(sizeof(__int128)==16);
int main() { return 0; }
''')
        r=subprocess.run(profile+['-std=gnu++23','-c',str(source),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        # Opposite dialect control, no macro injection and no invalid runtime.
        source.write_text('''#ifndef __STRICT_ANSI__
#error strict ISO dialect macro missing
#endif
int main() { return 0; }
''')
        r=subprocess.run(profile+['-std=c++23','-c',str(source),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        print('NATIVE_SDK_EXPLICIT_GNU_STRICT_DIALECT_PASS')
if __name__=='__main__':
    main()
