# SPDX-License-Identifier: Apache-2.0
"""Run the exact original PA32 abi-tagged-virtual-destructor-deleting-entry acceptance source."""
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
    p.add_argument('--fixture',type=Path,default=Path(__file__).resolve().parents[2]/'pa32/tests/link/700-abi-tagged-virtual-destructor-deleting-entry.t.1')
    args=p.parse_args()
    if not (args.cxx_include/'cstdio').is_file() or not (args.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <cstdio> and target c++config.h required')
    if not (args.sdk_lib/'libstdc++.so').is_file():
        p.error('actual packaged SDK libstdc++.so required')
    if not args.fixture.is_file():
        p.error('original PA32 abi-tagged-virtual-destructor-deleting-entry source required')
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
        # Preserve the two original inspect.cmd symbol counts.
        nm=subprocess.run(['nm',str(obj)],check=True,capture_output=True,text=True,timeout=30).stdout
        names=[line.split()[-1] for line in nm.splitlines() if line.strip()]
        deleting=names.count('_ZN4baseD0B2v1Ev')
        complete=names.count('_ZN4baseD1B2v1Ev')
        result=f'base_deleting_entry {deleting}\nbase_complete_entry {complete}\n'
        spec=args.fixture.with_suffix('').with_suffix('.ref.inspect')
        assert result==spec.read_text(),result
        print(result,end='')
        exe=d/'original'
        subprocess.run([str(args.elf_host_linker.resolve()),str(obj),'-L'+str(args.sdk_lib.resolve()),
                        '-Wl,-rpath,'+str(args.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        r=subprocess.run([str(exe)],capture_output=True,text=True,timeout=30)
        assert (r.returncode,r.stdout)==(0,'~derived\n~base\n'),(r.returncode,r.stdout,r.stderr)
        print('NATIVE_SDK_ABI_TAGGED_VIRTUAL_DESTRUCTOR_ORIGINAL_PASS')
if __name__=='__main__':
    main()
