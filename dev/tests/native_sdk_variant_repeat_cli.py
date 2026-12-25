# SPDX-License-Identifier: Apache-2.0
"""Actual packaged SDK variant repeated pointer alternative transitions."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <variant>
#ifndef __cpp_lib_variant
#error actual variant SDK feature not enabled
#endif
using V=std::variant<int*,int*>;
"""
BODY="""
constexpr bool check(int n){
    int data[3]={n,n+1,n+2};
    V x;
    if(x.index()!=0 || std::get<0>(x)!=nullptr) return false;
    x.emplace<1>(data+1);
    if(x.index()!=1 || std::get<1>(x)!=data+1 || std::get_if<0>(&x)!=nullptr) return false;
    x.emplace<0>(data+2);
    if(x.index()!=0 || std::get<0>(x)!=data+2 || std::get_if<1>(&x)!=nullptr) return false;
    x.emplace<1>(data);
    return x.index()==1 && std::get<1>(x)==data && *std::get<1>(x)==n;
}
static_assert(check(3));
extern "C" int exercise(int i,long l){return check(i)&&check(static_cast<int>(l))?0:1;}
"""
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--compiler',required=True,type=Path)
    p.add_argument('--elf-host-linker',required=True,type=Path)
    p.add_argument('--cxx-include',required=True,type=Path)
    p.add_argument('--target-include',required=True,type=Path)
    p.add_argument('--include',action='append',default=[],type=Path)
    a=p.parse_args()
    if not (a.cxx_include/'variant').is_file() or not (a.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <variant> and target c++config.h required')
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-std=c++23','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
             '-I'+str(a.target_include.resolve()),*('-I'+str(x.resolve()) for x in a.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'variant.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'variant.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int,long);\nint main(){return exercise(17,29)||exercise(-5,-13);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        bad=d/'bad.cpp'
        bad.write_text(PREFIX+'void bad(V* p){(void)std::get_if<int*>(p);}\n',encoding='ascii')
        r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
        assert r.returncode!=0 and 'static assertion failed' in r.stderr,r.stderr
        print('NATIVE_SDK_VARIANT_REPEAT_PASS')
if __name__=='__main__':
    main()
