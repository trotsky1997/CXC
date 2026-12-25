# SPDX-License-Identifier: Apache-2.0
"""Run the exact original PA32 lambda-noexcept-not-enforced acceptance source."""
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
    p.add_argument('--fixture',type=Path,default=Path(__file__).resolve().parents[2]/'pa32/tests/link/600-hosted-lambda-noexcept-not-enforced.t.1')
    args=p.parse_args()
    if not (args.cxx_include/'exception').is_file() or not (args.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <exception> and target c++config.h required')
    if not (args.sdk_lib/'libstdc++.so').is_file():
        p.error('actual packaged SDK libstdc++.so required')
    if not args.fixture.is_file():
        p.error('original PA32 lambda-noexcept-not-enforced source required')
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
        # Independently observe local catch versus escaping noexcept exception.
        source.write_text('''#include <exception>
#include <cstdlib>
#include <cstdio>
int stage = 0;
void term() {
  if (stage != 2) std::exit(3);
  std::puts("terminate-marker");
  std::exit(0);
}
int main() {
  std::set_terminate(term);
  auto handled = []() noexcept {
    try { throw 7; } catch (int n) { return n; }
  };
  if (handled()!=7) return 1;
  stage = 2;
  try { []() noexcept { throw 8; }(); }
  catch (...) { return 2; }
  return 4;
}
''')
        r=subprocess.run(profile+['-c',str(source),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        subprocess.run([str(args.elf_host_linker.resolve()),str(obj),'-L'+str(args.sdk_lib.resolve()),
                        '-Wl,-rpath,'+str(args.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        r=subprocess.run([str(exe)],capture_output=True,text=True,timeout=30)
        assert (r.returncode,r.stdout)==(0,'terminate-marker\n'),(r.returncode,r.stdout,r.stderr)
        print(r.stdout,end='')
        print('NATIVE_SDK_LAMBDA_NOEXCEPT_TERMINATE_ORIGINAL_PASS')
if __name__=='__main__':
    main()
