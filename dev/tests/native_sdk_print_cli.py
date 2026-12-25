# SPDX-License-Identifier: Apache-2.0
"""Actual packaged C++23 SDK print/println captured process output."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <print>
#if !defined(__cpp_lib_print) || __cpp_lib_print < 202207L
#error actual print SDK feature not enabled
#endif
"""
BODY="""
extern "C" int exercise(int n) {
    std::print("n={} ",n);
    std::println("hex={:04x}",static_cast<unsigned>(n));
    return 0;
}
"""
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--compiler',required=True,type=Path)
    p.add_argument('--elf-host-linker',required=True,type=Path)
    p.add_argument('--cxx-include',required=True,type=Path)
    p.add_argument('--target-include',required=True,type=Path)
    p.add_argument('--include',action='append',default=[],type=Path)
    p.add_argument('--sdk-lib',required=True,type=Path)
    a=p.parse_args()
    if not (a.sdk_lib/'libstdc++.so').is_file():
        p.error('actual SDK libstdc++.so required')
    if not (a.cxx_include/'print').is_file() or not (a.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <print> and target c++config.h required')
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-std=c++23','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
             '-I'+str(a.target_include.resolve()),*('-I'+str(x.resolve()) for x in a.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'print.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'print.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(255);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-L'+str(a.sdk_lib.resolve()),'-Wl,-rpath,'+str(a.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        r=subprocess.run([str(exe)],capture_output=True,text=True,timeout=20)
        assert r.returncode==0 and r.stdout=='n=17 hex=0011\nn=255 hex=00ff\n', (r.returncode,r.stdout,r.stderr)
        for name,op in [('bad_format','std::print("{:d}","text")')]:
            bad=d/(name+'.cpp')
            bad.write_text(PREFIX+'void bad(){(void)'+op+';}\n',encoding='ascii')
            r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and ('constant expression' in r.stderr or 'format' in r.stderr or 'constexpr' in r.stderr or 'consteval' in r.stderr),(name,r.stderr)
        print('NATIVE_SDK_PRINT_PASS')
if __name__=='__main__':
    main()
