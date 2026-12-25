# SPDX-License-Identifier: Apache-2.0
"""Run the exact original PA32 header-inline-unemitted-callee-signature acceptance source."""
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
    p.add_argument('--fixture',type=Path,default=Path(__file__).resolve().parents[2]/'pa32/tests/link/700-hosted-header-inline-unemitted-callee-signature.t.1')
    args=p.parse_args()
    if not (args.cxx_include/'streambuf').is_file() or not (args.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <streambuf> and target c++config.h required')
    if not (args.sdk_lib/'libstdc++.so').is_file():
        p.error('actual packaged SDK libstdc++.so required')
    if not args.fixture.is_file():
        p.error('original PA32 header-inline-unemitted-callee-signature source required')
    profile=[str(args.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-D_POSIX_C_SOURCE=200809L','-I'+str(args.cxx_include.resolve()),
             '-I'+str(args.target_include.resolve()),*('-I'+str(x.resolve()) for x in args.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        source=d/'original.cpp'
        # Preserve original file byte-for-byte. The .cpp suffix selects C++ mode.
        source.write_bytes(args.fixture.read_bytes())
        header=args.fixture.with_suffix('').with_suffix('.h')
        (d/header.name).write_bytes(header.read_bytes())
        obj=d/'original.o'
        r=subprocess.run(profile+['-c',str(source),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        exe=d/'original'
        subprocess.run([str(args.elf_host_linker.resolve()),str(obj),'-L'+str(args.sdk_lib.resolve()),
                        '-Wl,-rpath,'+str(args.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        r=subprocess.run([str(exe)],capture_output=True,text=True,timeout=30)
        assert r.returncode==0,(r.returncode,r.stdout,r.stderr)
        # A second executable exercises the original virtual member.
        calls=d/'calls.cpp'
        calls.write_text('#define main original_link_smoke_main\n#include "original.cpp"\n#undef main\n#include <sstream>\nint main() {\n    std::stringbuf buffer("ab",std::ios::in);\n    HeaderInlineDerived reader(&buffer);\n    HeaderInlineBase& base=reader;\n    if (base.next()!=\'a\') return 1;\n    if (base.next()!=\'b\') return 2;\n    if (base.next()!=std::char_traits<char>::eof()) return 3;\n    return 0;\n}\n')
        probe=d/'calls.o'
        r=subprocess.run(profile+['-c',str(calls),'-o',str(probe)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        calls_exe=d/'calls'
        subprocess.run([str(args.elf_host_linker.resolve()),str(probe),'-L'+str(args.sdk_lib.resolve()),
                        '-Wl,-rpath,'+str(args.sdk_lib.resolve()),'-lstdc++','-o',str(calls_exe)],check=True,timeout=60)
        r=subprocess.run([str(calls_exe)],capture_output=True,text=True,timeout=30)
        assert r.returncode==0,(r.returncode,r.stdout,r.stderr)
        print('NATIVE_SDK_HEADER_INLINE_UNEMITTED_CALLEE_SIGNATURE_ORIGINAL_PASS')
if __name__=='__main__':
    main()
