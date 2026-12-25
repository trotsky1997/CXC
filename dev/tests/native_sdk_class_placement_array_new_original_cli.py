# SPDX-License-Identifier: Apache-2.0
"""Run the exact original PA32 class-placement-array-new acceptance source."""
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
    p.add_argument('--fixture',type=Path,default=Path(__file__).resolve().parents[2]/'pa32/tests/link/600-hosted-class-placement-array-new.t.1')
    args=p.parse_args()
    if not (args.cxx_include/'new').is_file() or not (args.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <new> and target c++config.h required')
    if not (args.sdk_lib/'libstdc++.so').is_file():
        p.error('actual packaged SDK libstdc++.so required')
    if not args.fixture.is_file():
        p.error('original PA32 class-placement-array-new source required')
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
        # Distinct class-local nothrow allocation and matched release probe.
        source.write_text('''#include <new>
#include <cstdlib>
int entered = 0, constructed = 0, destroyed = 0, released = 0;
bool reject = false;
struct S {
  S() { ++constructed; }
  ~S() { ++destroyed; }
  static void* operator new[](std::size_t n, const std::nothrow_t&) noexcept {
    ++entered; return reject ? nullptr : std::malloc(n);
  }
  static void operator delete[](void* p) noexcept { ++released; std::free(p); }
};
int main() {
  S* p = new (std::nothrow) S[3];
  if (!p || entered != 1 || constructed != 3) return 1;
  delete[] p;
  if (destroyed != 3 || released != 1) return 2;
  reject = true;
  S* q = new (std::nothrow) S[2];
  return !q && entered == 2 && constructed == 3 && destroyed == 3 && released == 1 ? 0 : 3;
}
''')
        r=subprocess.run(profile+['-c',str(source),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        subprocess.run([str(args.elf_host_linker.resolve()),str(obj),'-L'+str(args.sdk_lib.resolve()),
                        '-Wl,-rpath,'+str(args.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        r=subprocess.run([str(exe)],capture_output=True,text=True,timeout=30)
        assert (r.returncode,r.stdout)==(0,''),(r.returncode,r.stdout,r.stderr)
        print('NATIVE_SDK_CLASS_PLACEMENT_ARRAY_NEW_ORIGINAL_PASS')
if __name__=='__main__':
    main()
