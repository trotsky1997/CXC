# SPDX-License-Identifier: Apache-2.0
"""Actual packaged SDK join_with lazy delimiter and inner iterator instrumentation."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <ranges>
#include <span>
#if !defined(__cpp_lib_ranges_join_with) || __cpp_lib_ranges_join_with < 202202L
#error actual ranges join_with SDK feature not enabled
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
    constexpr It begin()const{return {p,t,kind};}
    constexpr It end()const{return {e,t,kind};}
};
template<class T> concept CanJoin=requires(T& x){std::views::join_with(x,9);};
"""
BODY="""
static_assert(std::ranges::forward_range<R>);
static_assert(!std::ranges::bidirectional_range<R>);
static_assert(CanJoin<R[3]> && !CanJoin<int>);
constexpr bool check(int n){
    Trace t;
    int a[2]={n,n+1}, b[2]={n+2,n+3}, del[2]={7,8};
    R rows[3]={{a,a+2,&t,1},{a,a,&t,2},{b,b+2,&t,3}};
    R sep{del,del+2,&t,4};
    auto v=std::views::join_with(rows,sep);
    auto i=v.begin(), e=v.end();
    if(t.count!=0)return false;
    int expected[8]={n,n+1,7,8,7,8,n+2,n+3};
    int kinds[8]={1,1,4,4,4,4,3,3};
    int k=0;
    for(;i!=e;++i){
        if(k>=8 || *i!=expected[k] || t.count!=k)return false;
        ++k;
    }
    if(k!=8 || t.count!=8)return false;
    for(int j=0;j<8;++j)if(t.kind[j]!=kinds[j] || t.value[j]!=expected[j])return false;
    return true;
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
        src=d/'join_with.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'join_with.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,op in [('join','std::views::join_with(n,9)')]:
            bad=d/(name+'.cpp')
            bad.write_text(PREFIX+'void bad(){int n=3;(void)'+op+';}\n',encoding='ascii')
            r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and 'no viable function for the call' in r.stderr,(name,r.stderr)
        print('NATIVE_SDK_RANGES_JOIN_WITH_PROBE_PASS')
if __name__=='__main__':
    main()
