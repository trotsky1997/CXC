# SPDX-License-Identifier: Apache-2.0
"""Actual packaged C++23 SDK bidirectional spanstream and buffer rebinding."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <spanstream>
#include <span>
#if !defined(__cpp_lib_spanstream) || __cpp_lib_spanstream < 202106L
#error actual spanstream SDK feature not enabled
#endif
using B=std::spanstream;
static_assert(__is_constructible(B,std::span<char>));
static_assert(!__is_constructible(B,std::span<const char>));
"""
BODY="""
extern "C" int exercise(int n){
    char a[24]={};
    B b{std::span<char>(a)};
    b<<n<<' ';
    if(!b || b.span().data()!=a || b.span().size()==0)return 1;
    b.seekg(0);
    int value=0;
    b>>value;
    if(!b || value!=n)return 2;
    b.seekp(0);
    b<<'X';
    if(!b || a[0]!='X')return 3;
    char c[12]={};
    b.clear();
    b.span(std::span<char>(c));
    b<<42<<' ';
    if(!b || b.span().data()!=c || c[0]!='4' || c[1]!='2' || a[0]!='X')return 4;
    b.seekg(0);
    b>>value;
    return b && value==42?0:5;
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
    if not (a.cxx_include/'spanstream').is_file() or not (a.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <spanstream> and target c++config.h required')
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-std=c++23','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
             '-I'+str(a.target_include.resolve()),*('-I'+str(x.resolve()) for x in a.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'bidirectional_spanstream.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'bidirectional_spanstream.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-L'+str(a.sdk_lib.resolve()),'-Wl,-rpath,'+str(a.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,op in [('const_buffer','B(std::span<const char>{})')]:
            bad=d/(name+'.cpp')
            bad.write_text(PREFIX+'void bad(){(void)'+op+';}\n',encoding='ascii')
            r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and ('no viable function for the call' in r.stderr or 'conversion' in r.stderr or 'convert' in r.stderr or 'static assertion' in r.stderr),(name,r.stderr)
        print('NATIVE_SDK_BIDIRECTIONAL_SPANSTREAM_PASS')
if __name__=='__main__':
    main()
