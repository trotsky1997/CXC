# SPDX-License-Identifier: Apache-2.0
"""Run the exact original PA32 basic-ios-fallback acceptance source."""
import argparse
from pathlib import Path
import subprocess
import os
import stat
from tempfile import TemporaryDirectory

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--compiler',required=True,type=Path)
    p.add_argument('--elf-host-linker',required=True,type=Path)
    p.add_argument('--cxx-include',required=True,type=Path)
    p.add_argument('--target-include',required=True,type=Path)
    p.add_argument('--include',action='append',default=[],type=Path)
    p.add_argument('--sdk-lib',required=True,type=Path)
    p.add_argument('--fixture',type=Path,default=Path(__file__).resolve().parents[2]/'pa32/tests/link/600-hosted-basic-ios-disable-eh-fallback-link-smoke.t.1')
    args=p.parse_args()
    if not (args.cxx_include/'fstream').is_file() or not (args.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <fstream> and target c++config.h required')
    if not (args.sdk_lib/'libstdc++.so').is_file():
        p.error('actual packaged SDK libstdc++.so required')
    if not args.fixture.is_file():
        p.error('original PA32 basic-ios-fallback source required')
    sink=Path('/dev/null')
    if not stat.S_ISCHR(sink.stat().st_mode) or sink.stat().st_rdev!=os.makedev(1,3):
        p.error('original Linux null device required; refusing to open another path')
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
        # Separate read-only stream state probe: owned missing path and actual null device.
        source.write_text('''#include <fstream>
int main(int argc, char** argv) {
  if (argc != 2) return 1;
  std::ifstream good("/dev/null");
  if (good.fail() || !good || !good.is_open()) return 2;
  if (good.get()!=std::char_traits<char>::eof() || !good.eof() || !good.fail()) return 3;
  std::ifstream missing(argv[1]);
  return !missing.is_open() && missing.fail() && !missing ? 0 : 4;
}
''')
        r=subprocess.run(profile+['-c',str(source),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        subprocess.run([str(args.elf_host_linker.resolve()),str(obj),'-L'+str(args.sdk_lib.resolve()),
                        '-Wl,-rpath,'+str(args.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        missing=d/'absent-input.txt'
        assert not missing.exists()
        r=subprocess.run([str(exe),str(missing)],capture_output=True,text=True,timeout=30)
        assert (r.returncode,r.stdout)==(0,''),(r.returncode,r.stdout,r.stderr)
        print('NATIVE_SDK_BASIC_IOS_FALLBACK_ORIGINAL_PASS')
if __name__=='__main__':
    main()
