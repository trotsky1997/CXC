# SPDX-License-Identifier: Apache-2.0
"""Run the exact original PA32 closed-builtin-alias-collision acceptance source."""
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
    p.add_argument('--fixture',type=Path,default=Path(__file__).resolve().parents[2]/'pa32/tests/link/700-closed-builtin-alias-collision.t.1')
    args=p.parse_args()
    if not (args.cxx_include/'string').is_file() or not (args.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <string> and target c++config.h required')
    if not (args.sdk_lib/'libstdc++.so').is_file():
        p.error('actual packaged SDK libstdc++.so required')
    if not args.fixture.is_file():
        p.error('original PA32 closed-builtin-alias-collision source required')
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
        assert (r.returncode,r.stdout)==(0,''),(r.returncode,r.stdout,r.stderr)
        # Independently observe each call and prove no ordinary alias is selected.
        source.write_text('''int calls=0;
int target(int x) { ++calls; return x+1; }
int invoke(int (*)(int), int) { calls+=10; return 90; }
int* addressof(int&) { calls+=100; return nullptr; }
struct X { int value; X* operator&() { calls+=1000; return nullptr; } };
int main() {
  int n=4;
  X x{7};
  if (__builtin_invoke(&target,n)!=5 || calls!=1) return 1;
  if (invoke(&target,n)!=90 || calls!=11) return 2;
  if (__builtin_addressof(n)!=&n || calls!=11) return 3;
  if (addressof(n)!=nullptr || calls!=111) return 4;
  X* px=__builtin_addressof(x);
  if (!px || px->value!=7 || calls!=111) return 5;
  if (&x!=nullptr || calls!=1111) return 6;
  return 0;
}
''')
        r=subprocess.run(profile+['-c',str(source),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        subprocess.run([str(args.elf_host_linker.resolve()),str(obj),'-L'+str(args.sdk_lib.resolve()),
                        '-Wl,-rpath,'+str(args.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        r=subprocess.run([str(exe)],capture_output=True,text=True,timeout=30)
        assert (r.returncode,r.stdout)==(0,''),(r.returncode,r.stdout,r.stderr)
        print('NATIVE_SDK_CLOSED_BUILTIN_ALIAS_COLLISION_ORIGINAL_PASS')
if __name__=='__main__':
    main()
