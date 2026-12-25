# SPDX-License-Identifier: Apache-2.0
"""Actual packaged C++23 SDK pair reference proxy const assignment."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <utility>
using P=std::pair<int,long>;
using R=std::pair<int&,long&>;
template<class T, class U> concept CanAssign=requires(const T& x,const U& y){x=y;};
"""
BODY="""
static_assert(CanAssign<R,P>);
static_assert(!CanAssign<P,P>);
static_assert(__is_same(decltype(std::get<0>(std::declval<const R&>())),int&));
static_assert(__is_same(decltype(std::get<1>(std::declval<const R&>())),long&));
constexpr bool check(){
    int a=1;
    long b=2;
    const R dest(a,b);
    const P src(3,4L);
    const R& r=(dest=src);
    return &r==&dest && a==3 && b==4L && std::get<0>(dest)==3 && std::get<1>(dest)==4L;
}
static_assert(check());
extern "C" int exercise(int n,long m){
    int a=0;
    long b=0;
    const R dest(a,b);
    const P src(n,m);
    const R& r=(dest=src);
    return &r==&dest && a==n && b==m && std::get<0>(dest)==n &&std::get<1>(dest)==m ? 0:1;
}
"""

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--compiler',required=True,type=Path)
    p.add_argument('--elf-host-linker',required=True,type=Path)
    p.add_argument('--cxx-include',required=True,type=Path)
    p.add_argument('--target-include',required=True,type=Path)
    p.add_argument('--include',action='append',default=[],type=Path)
    a=p.parse_args()
    if not (a.cxx_include/'utility').is_file() or not (a.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <utility> and target c++config.h required')
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-std=c++23','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
             '-I'+str(a.target_include.resolve()),*('-I'+str(x.resolve()) for x in a.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'pair.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'pair.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int,long);\nint main(){return exercise(17,29)||exercise(-5,-13);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        bad=d/'bad.cpp'
        bad.write_text(PREFIX+'void bad(const P& x,const P& y){x=y;}\n',encoding='ascii')
        r=subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], str(bad)],capture_output=True,text=True,timeout=120)
        assert r.returncode!=0 and 'no viable assignment operator' in r.stderr,r.stderr
        print('NATIVE_SDK_PAIR_CONST_ASSIGN_PASS')
if __name__=='__main__':
    main()
