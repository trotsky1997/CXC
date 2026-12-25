# SPDX-License-Identifier: Apache-2.0
"""Run the exact original PA32 system-include-aggregate-field-copy acceptance source."""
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
    p.add_argument('--fixture',type=Path,default=Path(__file__).resolve().parents[2]/'pa32/tests/link/600-system-include-aggregate-field-copy.t.1')
    args=p.parse_args()
    if not (args.cxx_include/'new').is_file() or not (args.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <new> and target c++config.h required')
    if not (args.sdk_lib/'libstdc++.so').is_file():
        p.error('actual packaged SDK libstdc++.so required')
    if not args.fixture.is_file():
        p.error('original PA32 system-include-aggregate-field-copy source required')
    profile=[str(args.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-D_POSIX_C_SOURCE=200809L','-I'+str(args.cxx_include.resolve()),
             '-I'+str(args.target_include.resolve()),*('-I'+str(x.resolve()) for x in args.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        source=d/'original.cpp'
        header=args.fixture.with_suffix('').with_suffix('.helper.h')
        (d/header.name).write_bytes(header.read_bytes())
        profile += ['-isystem',str(d)]
        # Preserve original file byte-for-byte. The .cpp suffix selects C++ mode.
        source.write_bytes(args.fixture.read_bytes())
        obj=d/'original.o'
        r=subprocess.run(profile+['-c',str(source),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        exe=d/'original'
        subprocess.run([str(args.elf_host_linker.resolve()),str(obj),'-L'+str(args.sdk_lib.resolve()),
                        '-Wl,-rpath,'+str(args.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        r=subprocess.run([str(exe)],capture_output=True,text=True,timeout=30)
        assert (r.returncode,r.stdout)==(0,''),(r.returncode,r.stdout,r.stderr)
        # Additional test-local copy/move data flow using that same unchanged system header.
        source.write_text('''#include <600-system-include-aggregate-field-copy.helper.h>
struct Entry { SystemBuffer<int> buffer; };
int main() {
  SystemBuffer<int> source(7);
  Entry copied{source};
  if (source.value!=7 || copied.buffer.value!=8) return 1;
  Entry moved{static_cast<SystemBuffer<int>&&>(source)};
  return moved.buffer.value==7 && source.value==0 && copied.buffer.value==8 ? 0 : 2;
}
''')
        r=subprocess.run(profile+['-c',str(source),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        subprocess.run([str(args.elf_host_linker.resolve()),str(obj),'-L'+str(args.sdk_lib.resolve()),
                        '-Wl,-rpath,'+str(args.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        r=subprocess.run([str(exe)],capture_output=True,text=True,timeout=30)
        assert (r.returncode,r.stdout)==(0,''),(r.returncode,r.stdout,r.stderr)
        print('NATIVE_SDK_SYSTEM_INCLUDE_AGGREGATE_FIELD_COPY_ORIGINAL_PASS')
if __name__=='__main__':
    main()
