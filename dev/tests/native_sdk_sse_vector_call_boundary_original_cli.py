# SPDX-License-Identifier: Apache-2.0
"""Run the exact original PA32 sse-vector-call-boundary acceptance source."""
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
    p.add_argument('--fixture',type=Path,default=Path(__file__).resolve().parents[2]/'pa32/tests/link/600-sse-vector-call-boundary.t.1')
    args=p.parse_args()
    if platform.machine() != 'x86_64':
        p.error('original ABI fixture requires x86-64 baseline SSE2')
    if not any((d/'emmintrin.h').is_file() for d in args.include):
        p.error('actual SDK intrinsic header required')
    if not (args.cxx_include/'typeinfo').is_file() or not (args.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <typeinfo> and target c++config.h required')
    if not (args.sdk_lib/'libstdc++.so').is_file():
        p.error('actual packaged SDK libstdc++.so required')
    if not args.fixture.is_file():
        p.error('original PA32 sse-vector-call-boundary source required')
    profile=[str(args.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-D_POSIX_C_SOURCE=200809L','-I'+str(args.cxx_include.resolve()),
             '-I'+str(args.target_include.resolve()),*('-I'+str(x.resolve()) for x in args.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        source=d/'original.cpp'
        # Preserve exact original caller, header and host helper, as the
        # original cpptoolchain worker builds .lib.oracle.cpp on the host.
        base=args.fixture.with_suffix('').with_suffix('')
        header=base.with_suffix('.shared.h')
        provider=base.with_suffix('.lib.oracle.cpp')
        (d/header.name).write_bytes(header.read_bytes())
        host_source=d/provider.name
        host_source.write_bytes(provider.read_bytes())
        host_obj=d/'liboracle.o'
        subprocess.run([str(args.elf_host_linker.resolve()),'-c',
                        str(host_source),'-o',str(host_obj)],check=True,timeout=60)
        # The original .link.flags requires the host oracle object.
        source.write_bytes(args.fixture.read_bytes())
        obj=d/'original.o'
        r=subprocess.run(profile+['-c',str(source),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        exe=d/'original'
        subprocess.run([str(args.elf_host_linker.resolve()),str(obj),str(host_obj),'-L'+str(args.sdk_lib.resolve()),
                        '-Wl,-rpath,'+str(args.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        r=subprocess.run([str(exe)],capture_output=True,text=True,timeout=30)
        assert (r.returncode,r.stdout)==(0,'0 1.875 2.75 3.5\n394 667.5\n12 15 15 15\n2 4 6 8\n6 8\n-1 -2\n5 3.5\n7 6 5 4\n39\n234\n1 2 3 4\n0 1.875 2.75 3.5\n444 991.5\n15 17 15 13\n2 0.25 0.5 1\n10 18\n-1 -3\n8 2.25\n4 5 6 7\n'),(r.returncode,r.stdout,r.stderr)
        print('NATIVE_SDK_SSE_VECTOR_CALL_BOUNDARY_ORIGINAL_PASS')
if __name__=='__main__':
    main()
