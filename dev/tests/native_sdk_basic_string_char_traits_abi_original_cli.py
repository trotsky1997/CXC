# SPDX-License-Identifier: Apache-2.0
"""Run the exact original PA32 basic-string-char-traits-abi-link-smoke acceptance source."""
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
    p.add_argument('--fixture',type=Path,default=Path(__file__).resolve().parents[2]/'pa32/tests/link/600-hosted-basic-string-char-traits-abi-link-smoke-link-smoke.t.1')
    args=p.parse_args()
    if not (args.cxx_include/'string').is_file() or not (args.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <string> and target c++config.h required')
    if not (args.sdk_lib/'libstdc++.so').is_file():
        p.error('actual packaged SDK libstdc++.so required')
    if not args.fixture.is_file():
        p.error('original PA32 basic-string-char-traits-abi-link-smoke source required')
    profile=[str(args.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-D_POSIX_C_SOURCE=200809L','-I'+str(args.cxx_include.resolve()),
             '-I'+str(args.target_include.resolve()),*('-I'+str(x.resolve()) for x in args.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        # The original paired TUs and shared header are copied byte-for-byte.
        sources=[args.fixture, args.fixture.with_suffix('.2')]
        header=args.fixture.with_suffix('').with_suffix('.shared.h')
        (d/header.name).write_bytes(header.read_bytes())
        objs=[]
        for index, original in enumerate(sources):
            source=d/f'original-{index}.cpp'
            source.write_bytes(original.read_bytes())
            obj=d/f'original-{index}.o'
            r=subprocess.run(profile+['-c',str(source),'-o',str(obj)],capture_output=True,text=True,timeout=120)
            assert r.returncode==0,(original,r.stderr)
            objs.append(str(obj))
        exe=d/'original'
        subprocess.run([str(args.elf_host_linker.resolve()),*objs,'-L'+str(args.sdk_lib.resolve()),
                        '-Wl,-rpath,'+str(args.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        r=subprocess.run([str(exe)],capture_output=True,text=True,timeout=30)
        assert (r.returncode,r.stdout)==(0,''),(r.returncode,r.stdout,r.stderr)
        # Distinct two-TU const/mutable reference and data-flow instrumentation.
        provider=d/'probe-provider.cpp'
        provider.write_text('''#include <string>
int observe(const std::basic_string<char,std::char_traits<char>,std::allocator<char>>& lhs,
            std::basic_string<char,std::char_traits<char>,std::allocator<char>>& rhs) {
  bool equal_size = lhs.size() == rhs.size();
  rhs.assign(lhs);
  return equal_size ? 1 : 2;
}
''')
        caller=d/'probe-caller.cpp'
        caller.write_text('''#include <string>
int observe(const std::string&, std::string&);
int main() {
  const std::string lhs("ok");
  std::string same("hi"), different("long");
  if (observe(lhs,same)!=1 || same!="ok" || lhs!="ok") return 1;
  return observe(lhs,different)==2 && different=="ok" && lhs=="ok" ? 0 : 2;
}
''')
        probes=[]
        for source in (provider, caller):
            obj=source.with_suffix('.o')
            r=subprocess.run(profile+['-c',str(source),'-o',str(obj)],capture_output=True,text=True,timeout=120)
            assert r.returncode==0,(source,r.stderr)
            probes.append(str(obj))
        subprocess.run([str(args.elf_host_linker.resolve()),*probes,'-L'+str(args.sdk_lib.resolve()),
                        '-Wl,-rpath,'+str(args.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        r=subprocess.run([str(exe)],capture_output=True,text=True,timeout=30)
        assert (r.returncode,r.stdout)==(0,''),(r.returncode,r.stdout,r.stderr)
        print('NATIVE_SDK_BASIC_STRING_CHAR_TRAITS_ABI_ORIGINAL_PASS')
if __name__=='__main__':
    main()
