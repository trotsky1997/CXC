# SPDX-License-Identifier: Apache-2.0
"""Actual packaged C++23 SDK out_ptr/inout_ptr unique_ptr ownership."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <memory>
#if !defined(__cpp_lib_out_ptr) || __cpp_lib_out_ptr < 202106L
#error actual out_ptr SDK feature not enabled
#endif
using P=std::unique_ptr<int>;
void make_int(int** p,int n){*p=new int(n);}
void replace_int(int** p,int n){int* old=*p;*p=new int(n);delete old;}
"""
BODY="""
extern "C" int exercise(int n){
    P x;
    make_int(std::out_ptr(x),n);
    if(!x || *x!=n) return 1;
    make_int(std::out_ptr(x),n+1);
    if(!x || *x!=n+1) return 2;
    replace_int(std::inout_ptr(x),n+2);
    if(!x || *x!=n+2) return 3;
    int* before=x.get();
    { auto p=std::inout_ptr(x); int** raw=p; if(*raw!=before) return 4; }
    return x && x.get()==before && *x==n+2 ? 0:5;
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
    if not (a.cxx_include/'memory').is_file() or not (a.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <memory> and target c++config.h required')
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-std=c++23','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
             '-I'+str(a.target_include.resolve()),*('-I'+str(x.resolve()) for x in a.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'out_ptr.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'out_ptr.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-L'+str(a.sdk_lib.resolve()),'-Wl,-rpath,'+str(a.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,op in [('wrong_pointer','take_double(std::out_ptr(p))')]:
            bad=d/(name+'.cpp')
            bad.write_text(PREFIX+'void take_double(double**); void bad(){P p;(void)'+op+';}\n',encoding='ascii')
            r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and ('no viable function for the call' in r.stderr or 'conversion' in r.stderr or 'convert' in r.stderr or 'static assertion' in r.stderr),(name,r.stderr)
        print('NATIVE_SDK_OUT_PTR_PASS')
if __name__=='__main__':
    main()
