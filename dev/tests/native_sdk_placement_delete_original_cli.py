# SPDX-License-Identifier: Apache-2.0
"""Run the exact original PA32 placement-delete-on-ctor-throw acceptance source."""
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
    p.add_argument('--fixture',type=Path,default=Path(__file__).resolve().parents[2]/'pa32/tests/link/600-hosted-placement-delete-on-ctor-throw.t.1')
    args=p.parse_args()
    if not (args.cxx_include/'new').is_file() or not (args.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <new> and target c++config.h required')
    if not (args.sdk_lib/'libstdc++.so').is_file():
        p.error('actual packaged SDK libstdc++.so required')
    if not args.fixture.is_file():
        p.error('original PA32 placement-delete-on-ctor-throw source required')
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
        # Separate instrumented valid allocation and exceptional initialization.
        source.write_text('''#include <new>
#include <cstdlib>
int trace = 0;
int good_pointer = 0, good_tag = 0;
void* last;
void* operator new(std::size_t n, int tag) {
  if (tag != 7) throw std::bad_alloc();
  last = std::malloc(n);
  if (!last) throw std::bad_alloc();
  trace = trace * 10 + 1;
  return last;
}
void operator delete(void* p, int tag) {
  good_pointer = (p == last);
  good_tag = (tag == 7);
  trace = trace * 10 + 3;
  std::free(p);
  last = nullptr;
}
struct X { X() { trace = trace * 10 + 2; throw 42; } };
int main() {
  try { new (7) X; return 1; }
  catch (int n) { if (n != 42) return 2; trace = trace * 10 + 4; }
  catch (...) { return 3; }
  if (trace != 1234 || !good_pointer || !good_tag || last) return 4;
  try { new (8) X; return 5; }
  catch (const std::bad_alloc&) {}
  catch (...) { return 6; }
  return trace == 1234 ? 0 : 7;
}
''')
        r=subprocess.run(profile+['-c',str(source),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        subprocess.run([str(args.elf_host_linker.resolve()),str(obj),'-L'+str(args.sdk_lib.resolve()),
                        '-Wl,-rpath,'+str(args.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        r=subprocess.run([str(exe)],capture_output=True,text=True,timeout=30)
        assert (r.returncode,r.stdout)==(0,''),(r.returncode,r.stdout,r.stderr)
        print('NATIVE_SDK_PLACEMENT_DELETE_ORIGINAL_PASS')
if __name__=='__main__':
    main()
