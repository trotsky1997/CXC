# SPDX-License-Identifier: Apache-2.0
"""Actual packaged SDK bounded as_const and constant range iterators."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <ranges>
#include <span>
#if !defined(__cpp_lib_ranges_as_const) || __cpp_lib_ranges_as_const < 202207L
#error actual ranges as_const SDK feature not enabled
#endif
using V=decltype(std::declval<int(&)[3]>() | std::views::as_const);
template<class T> concept CanView=requires(T& x){std::views::as_const(x);};
template<class T> concept CanWrite=requires(T& x){*x.begin()=3;};
"""
BODY="""
static_assert(std::ranges::sized_range<V> && std::ranges::random_access_range<V>);
static_assert(__is_same(std::ranges::range_reference_t<V>,const int&));
static_assert(CanView<int[3]> && !CanView<int>);
static_assert(!CanWrite<V>);
constexpr bool check(int n){
    int a[3]={n,n+1,n+2};
    auto v=a | std::views::as_const;
    if(v.size()!=3 || &*v.begin()!=&a[0] || v[2]!=n+2) return false;
    std::span<int> s(a);
    auto it=std::ranges::cbegin(s);
    auto last=std::ranges::cend(s);
    static_assert(__is_same(decltype(*it),const int&));
    int i=0;
    for(;it!=last;++it){if(*it!=n+i) return false;++i;}
    if(i!=3) return false;
    a[1]=n+10;
    const auto shallow=s;
    auto cv=shallow | std::views::as_const;
    static_assert(__is_same(std::ranges::range_reference_t<decltype(cv)>,const int&));
    auto empty=a | std::views::take(0) | std::views::as_const;
    return v[1]==n+10 && cv[1]==n+10 &&
        empty.size()==0 && empty.begin()==empty.end();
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
        src=d/'as_const.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'as_const.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,op in [('as_const','std::views::as_const(n)'),('write','*v.begin()=3')]:
            bad=d/(name+'.cpp')
            bad.write_text(PREFIX+'void bad(){int n=3;int a[3]={1,2,3};auto v=a | std::views::as_const;(void)('+op+');}\n',encoding='ascii')
            r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and ('no viable function for the call' in r.stderr or 'const' in r.stderr or 'modifiable' in r.stderr),(name,r.stderr)
        print('NATIVE_SDK_RANGES_AS_CONST_PASS')
if __name__=='__main__':
    main()
