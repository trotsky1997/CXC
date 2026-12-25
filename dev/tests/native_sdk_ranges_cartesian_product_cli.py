# SPDX-License-Identifier: Apache-2.0
"""Actual packaged SDK bounded cartesian_product order, tuple refs and empty factor."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <ranges>
#if !defined(__cpp_lib_ranges_cartesian_product) || __cpp_lib_ranges_cartesian_product < 202207L
#error actual ranges cartesian_product SDK feature not enabled
#endif
using V=decltype(std::views::cartesian_product(std::declval<int(&)[2]>(),std::declval<int(&)[3]>()));
template<class T> concept CanProduct=requires(int(&a)[2],T& x){std::views::cartesian_product(a,x);};
"""
BODY="""
static_assert(std::ranges::sized_range<V>);
static_assert(std::ranges::random_access_range<V>);
static_assert(CanProduct<int[3]> && !CanProduct<int>);
constexpr bool check(int n){
    int a[2]={n,n+1}, b[3]={n+2,n+3,n+4};
    auto v=std::views::cartesian_product(a,b);
    if(v.size()!=6) return false;
    int i=0;
    for(auto item:v){
        if(std::get<0>(item)!=a[i/3] || std::get<1>(item)!=b[i%3]) return false;
        ++i;
    }
    if(i!=6) return false;
    auto first=*v.begin();
    std::get<0>(first)=n+10;
    auto t=v[1];
    if(std::get<0>(t)!=n+10 || a[0]!=n+10) return false;
    int c[2]={7,8};
    auto triple=std::views::cartesian_product(a,b,c);
    if(triple.size()!=12) return false;
    auto last=triple[11];
    if(std::get<0>(last)!=n+1 || std::get<1>(last)!=n+4 || std::get<2>(last)!=8) return false;
    auto empty=std::views::cartesian_product(a,b | std::views::take(0));
    return empty.size()==0 && empty.begin()==empty.end();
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
        src=d/'cartesian.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'cartesian.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,op in [('product','std::views::cartesian_product(a,n)')]:
            bad=d/(name+'.cpp')
            bad.write_text(PREFIX+'void bad(){int n=3;int a[2]={1,2};(void)'+op+';}\n',encoding='ascii')
            r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and 'no viable function for the call' in r.stderr,(name,r.stderr)
        print('NATIVE_SDK_RANGES_CARTESIAN_PRODUCT_PASS')
if __name__=='__main__':
    main()
