# SPDX-License-Identifier: Apache-2.0
"""Run the exact original PA32 inline-late-static-definition acceptance source."""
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
    p.add_argument('--fixture',type=Path,default=Path(__file__).resolve().parents[2]/'pa32/tests/link/600-inline-late-static-definition.t.1')
    args=p.parse_args()
    if not (args.cxx_include/'new').is_file() or not (args.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <new> and target c++config.h required')
    if not (args.sdk_lib/'libstdc++.so').is_file():
        p.error('actual packaged SDK libstdc++.so required')
    if not args.fixture.is_file():
        p.error('original PA32 inline-late-static-definition source required')
    profile=[str(args.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux','-std=c++17',
             '-D_POSIX_C_SOURCE=200809L','-I'+str(args.cxx_include.resolve()),
             '-I'+str(args.target_include.resolve()),*('-I'+str(x.resolve()) for x in args.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        source=d/'original.cpp'
        # Preserve exact original caller, header and host helper, as the
        # original cpptoolchain worker builds .lib.provider.cpp on the host.
        base=args.fixture.with_suffix('').with_suffix('')
        header=base.with_suffix('.h')
        provider=base.with_suffix('.lib.provider.cpp')
        (d/header.name).write_bytes(header.read_bytes())
        host_source=d/provider.name
        host_source.write_bytes(provider.read_bytes())
        host_obj=d/'libprovider.o'
        subprocess.run([str(args.elf_host_linker.resolve()),'-std=c++17','-c',
                        str(host_source),'-o',str(host_obj)],check=True,timeout=60)
        # The original .flags requires C++17.
        source.write_bytes(args.fixture.read_bytes())
        obj=d/'original.o'
        r=subprocess.run(profile+['-c',str(source),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        second=d/'second.cpp'
        second.write_bytes(args.fixture.with_suffix('.2').read_bytes())
        second_obj=d/'second.o'
        r=subprocess.run(profile+['-c',str(second),'-o',str(second_obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        exe=d/'original'
        subprocess.run([str(args.elf_host_linker.resolve()),str(obj),str(second_obj),str(host_obj),'-L'+str(args.sdk_lib.resolve()),
                        '-Wl,-rpath,'+str(args.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        r=subprocess.run([str(exe)],capture_output=True,text=True,timeout=30)
        assert (r.returncode,r.stdout)==(0,''),(r.returncode,r.stdout,r.stderr)
        print('NATIVE_SDK_INLINE_LATE_STATIC_DEFINITION_ORIGINAL_PASS')
if __name__=='__main__':
    main()
