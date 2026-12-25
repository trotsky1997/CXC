# SPDX-License-Identifier: Apache-2.0
"""Actual packaged SDK enumerate iter_move reference and move-only consumption instrumentation."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <ranges>
#ifndef __cpp_lib_ranges_enumerate
#error actual ranges enumerate SDK feature not enabled
#endif

struct Trace{int count=0;int value[3]={};};
struct Item{
    Trace* t;
    int n;
    constexpr Item(Trace* tt,int nn):t(tt),n(nn){}
    Item(const Item&)=delete;
    constexpr Item(Item&& x):t(x.t),n(x.n){
        if(t->count<3)t->value[t->count]=n;
        ++t->count;x.n=-999;
    }
};
using V=decltype(std::declval<Item(&)[3]>() | std::views::enumerate);
template<class T> concept CanEnumerate=requires(T& x){std::views::enumerate(x);};
"""
BODY="""
static_assert(CanEnumerate<Item[3]> && !CanEnumerate<int>);
constexpr bool check(int n){
    Trace t;
    Item a[3]={{&t,n},{&t,n+1},{&t,n+2}};
    auto v=a | std::views::enumerate;
    auto i=v.begin();
    auto ordinary=*i;
    if(std::get<0>(ordinary)!=0 || &std::get<1>(ordinary)!=a || t.count!=0)return false;
    for(int k=0;k<3;++k,++i){
        auto pair=std::ranges::iter_move(i);
        static_assert(__is_same(decltype(std::get<1>(std::move(pair))),Item&&));
        if(std::get<0>(pair)!=k || &std::get<1>(pair)!=a+k || t.count!=k)return false;
        Item moved(std::get<1>(std::move(pair)));
        if(moved.n!=n+k || a[k].n!=-999 || t.count!=k+1 || t.value[k]!=n+k)return false;
    }
    return i==v.end() && t.count==3;
}
static_assert(check(3));
extern "C" int exercise(int n){return check(n)?0:1;}
"""
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--compiler',required=True,type=Path)
    p.add_argument('--elf-host-linker',required=True,type=Path)
    p.add_argument('--cxx-include',required=True,type=Path)
    p.add_argument('--target-include',required=True,type=Path)
    p.add_argument('--include',action='append',default=[],type=Path)
    a=p.parse_args()
    if not (a.cxx_include/'ranges').is_file() or not (a.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <ranges> and target c++config.h required')
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-std=c++23','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
             '-I'+str(a.target_include.resolve()),*('-I'+str(x.resolve()) for x in a.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'enumerate.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'enumerate.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,op in [('enumerate','std::views::enumerate(n)')]:
            bad=d/(name+'.cpp')
            bad.write_text(PREFIX+'void bad(){int n=3;(void)'+op+';}\n',encoding='ascii')
            r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and 'no viable function for the call' in r.stderr,(name,r.stderr)
        print('NATIVE_SDK_RANGES_ENUMERATE_PROBE_PASS')
if __name__=='__main__':
    main()
