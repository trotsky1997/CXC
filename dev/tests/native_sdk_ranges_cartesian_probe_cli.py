# SPDX-License-Identifier: Apache-2.0
"""Actual packaged SDK forward cartesian product carry operation instrumentation."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <ranges>
#if !defined(__cpp_lib_ranges_cartesian_product) || __cpp_lib_ranges_cartesian_product < 202207L
#error actual ranges cartesian_product SDK feature not enabled
#endif

struct Trace{int count=0;int kind[8]={};int value[8]={};};
struct It{
    using value_type=int;
    using difference_type=std::ptrdiff_t;
    using iterator_category=std::forward_iterator_tag;
    using iterator_concept=std::forward_iterator_tag;
    int* p=nullptr;
    Trace* t=nullptr;
    int kind=0;
    constexpr int& operator*()const{return *p;}
    constexpr It& operator++(){
        if(t->count<8){t->kind[t->count]=kind;t->value[t->count]=*p;}
        ++t->count;++p;return *this;
    }
    constexpr It operator++(int){It old=*this;++*this;return old;}
    friend constexpr bool operator==(const It& x,const It& y){return x.p==y.p;}
};
struct R{
    int* p;int* e;Trace* t;int kind;
    constexpr It begin(){return {p,t,kind};}
    constexpr It end(){return {e,t,kind};}
};
template<class T> concept CanProduct=requires(int(&a)[2],T& x){std::views::cartesian_product(a,x);};
"""
BODY="""
static_assert(std::ranges::forward_range<R>);
static_assert(!std::ranges::bidirectional_range<R>);
static_assert(CanProduct<R> && !CanProduct<int>);
constexpr bool check(int n){
    Trace t;
    int a[2]={n,n+1}, b[3]={n+2,n+3,n+4};
    R x{a,a+2,&t,1}, y{b,b+3,&t,2};
    auto v=std::views::cartesian_product(x,y);
    auto i=v.begin(), e=v.end();
    if(t.count!=0)return false;
    int k=0;
    for(;i!=e;++i){
        auto pair=*i;
        if(k>=6 || std::get<0>(pair)!=a[k/3] || std::get<1>(pair)!=b[k%3])return false;
        ++k;
    }
    if(k!=6 || t.count!=8)return false;
    int kinds[8]={2,2,2,1,2,2,2,1};
    int values[8]={n+2,n+3,n+4,n,n+2,n+3,n+4,n+1};
    for(int j=0;j<8;++j)if(t.kind[j]!=kinds[j] || t.value[j]!=values[j])return false;
    Trace z;
    R zfirst{a,a+2,&z,1}, empty{b,b,&z,2};
    auto none=std::views::cartesian_product(zfirst,empty);
    return none.begin()==none.end() && z.count==0;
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
        print('NATIVE_SDK_RANGES_CARTESIAN_PROBE_PASS')
if __name__=='__main__':
    main()
