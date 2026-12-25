# SPDX-License-Identifier: Apache-2.0
"""Run the exact original PA32 eh-noexcept-try-arrays acceptance source."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--compiler',required=True,type=Path)
    p.add_argument('--host-cc',default=Path('/usr/bin/gcc'),type=Path)
    p.add_argument('--elf-host-linker',required=True,type=Path)
    p.add_argument('--cxx-include',required=True,type=Path)
    p.add_argument('--target-include',required=True,type=Path)
    p.add_argument('--include',action='append',default=[],type=Path)
    p.add_argument('--sdk-lib',required=True,type=Path)
    p.add_argument('--fixture',type=Path,default=Path(__file__).resolve().parents[2]/'pa32/tests/link/600-hosted-eh-noexcept-try-arrays.t.1')
    args=p.parse_args()
    if not (args.cxx_include/'initializer_list').is_file() or not (args.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <initializer_list> and target c++config.h required')
    if not (args.sdk_lib/'libstdc++.so').is_file():
        p.error('actual packaged SDK libstdc++.so required')
    if not args.fixture.is_file():
        p.error('original PA32 eh-noexcept-try-arrays source required')
    profile=[str(args.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-D_POSIX_C_SOURCE=200809L','-I'+str(args.cxx_include.resolve()),
             '-I'+str(args.target_include.resolve()),*('-I'+str(x.resolve()) for x in args.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        source=d/'original.cpp'
        base=args.fixture.with_suffix('').with_suffix('')
        header=base.with_suffix('.helper.h')
        (d/header.name).write_bytes(header.read_bytes())
        host_source=d/'hostwrite.c'
        host_source.write_bytes(base.with_suffix('.lib.hostwrite.c').read_bytes())
        host_obj=d/'libhostwrite.o'
        subprocess.run([str(args.host_cc.resolve()),'-c',str(host_source),'-o',str(host_obj)],check=True,timeout=60)
        # Preserve original file byte-for-byte. The .cpp suffix selects C++ mode.
        source.write_bytes(args.fixture.read_bytes())
        obj=d/'original.o'
        r=subprocess.run(profile+['-c',str(source),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        exe=d/'original'
        subprocess.run([str(args.elf_host_linker.resolve()),str(obj),str(host_obj),'-L'+str(args.sdk_lib.resolve()),
                        '-Wl,-rpath,'+str(args.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        r=subprocess.run([str(exe)],capture_output=True,text=True,timeout=30)
        assert (r.returncode,r.stdout)==(0,base.with_suffix('.ref.program.stdout').read_text()),(r.returncode,r.stdout,r.stderr)
        print(r.stdout,end='')
        print('NATIVE_SDK_EH_NOEXCEPT_TRY_ARRAYS_ORIGINAL_PASS')
if __name__=='__main__':
    main()
