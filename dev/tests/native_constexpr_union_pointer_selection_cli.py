# SPDX-License-Identifier: Apache-2.0
"""C++23 local nested union pointer selection across construct_at."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <memory>
union Tail {
    int* second;
    constexpr Tail(int* p):second(p){}
};
union U {
    int* first;
    Tail rest;
    constexpr U():first(nullptr){}
};
"""
BODY="""
constexpr bool check(int n){
    int a[3]={n,n+1,n+2};
    U u;
    if(u.first!=nullptr) return false;
    std::construct_at(&u.rest,a+1);
    if(u.rest.second!=a+1) return false;
    std::construct_at(&u.first,a+2);
    if(u.first!=a+2) return false;
    std::construct_at(&u.rest,a);
    return u.rest.second==a && *u.rest.second==n;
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
    if not (a.cxx_include/'memory').is_file() or not (a.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <memory> and target c++config.h required')
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-std=c++23','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
             '-I'+str(a.target_include.resolve()),*('-I'+str(x.resolve()) for x in a.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'union.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'union.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int,long);\nint main(){return exercise(17,29)||exercise(-5,-13);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        bad=d/'bad.cpp'
        for code in (
            'constexpr bool bad(){int a=1;U u;std::construct_at(&u.rest,&a);return u.first==nullptr;} static_assert(bad());',
            'constexpr bool bad(){int a=1;U u;auto p=&u.first;std::construct_at(&u.rest,&a);return *p==nullptr;} static_assert(bad());',
        ):
            bad.write_text(PREFIX+code+'\n',encoding='ascii')
            r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and ('inactive union member' in r.stderr or 'constant expression' in r.stderr),r.stderr
        print('NATIVE_CONSTEXPR_UNION_POINTER_SELECTION_PASS')
if __name__=='__main__':
    main()
