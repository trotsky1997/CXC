# SPDX-License-Identifier: Apache-2.0
"""Run the exact original PA32 hosted-intrinsic-headers acceptance source."""
import argparse
import platform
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
    p.add_argument('--fixture',type=Path,default=Path(__file__).resolve().parents[2]/'pa32/tests/link/600-hosted-intrinsic-headers.t.1')
    args=p.parse_args()
    if platform.machine() != 'x86_64':
        p.error('original SSE2 runtime requires x86-64 baseline ISA')
    if not any((d/'emmintrin.h').is_file() for d in args.include):
        p.error('actual SDK intrinsic header required')
    if not (args.cxx_include/'string').is_file() or not (args.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <string> and target c++config.h required')
    if not (args.sdk_lib/'libstdc++.so').is_file():
        p.error('actual packaged SDK libstdc++.so required')
    if not args.fixture.is_file():
        p.error('original PA32 hosted-intrinsic-headers source required')
    profile=[str(args.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-D_POSIX_C_SOURCE=200809L','-I'+str(args.cxx_include.resolve()),
             '-I'+str(args.target_include.resolve()),*('-I'+str(x.resolve()) for x in args.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        source=d/'original.cpp'
        # Preserve original file byte-for-byte. The .cpp suffix selects C++ mode.
        source.write_bytes(args.fixture.read_bytes())
        obj=d/'original.o'
        r=subprocess.run(profile+['-c',str(source),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        exe=d/'original'
        subprocess.run([str(args.elf_host_linker.resolve()),str(obj),'-L'+str(args.sdk_lib.resolve()),
                        '-Wl,-rpath,'+str(args.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        r=subprocess.run([str(exe)],capture_output=True,text=True,timeout=30)
        assert (r.returncode,r.stdout)==(0,'1.5 5 10.5 18 1.5\n11 12 13 14 11 5 65527 1.5\naligned 0 sum 2016\n4030201 3\n'),(r.returncode,r.stdout,r.stderr)
        print('NATIVE_SDK_HOSTED_INTRINSIC_HEADERS_ORIGINAL_PASS')
if __name__=='__main__':
    main()
