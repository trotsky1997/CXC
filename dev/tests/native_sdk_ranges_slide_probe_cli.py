# SPDX-License-Identifier: Apache-2.0
"""Actual packaged SDK forward slide_view cache and iterator instrumentation."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <ranges>
#if !defined(__cpp_lib_ranges_slide) || __cpp_lib_ranges_slide < 202202L
#error actual ranges slide SDK feature not enabled
#endif

struct Trace {int increments=0;};
struct It{
    using value_type=int;
    using difference_type=std::ptrdiff_t;
    using iterator_category=std::forward_iterator_tag;
    using iterator_concept=std::forward_iterator_tag;
    int* p=nullptr;
    Trace* t=nullptr;
    constexpr int& operator*()const{return *p;}
    constexpr It& operator++(){++t->increments;++p;return *this;}
    constexpr It operator++(int){It old=*this;++*this;return old;}
    friend constexpr bool operator==(const It& a,const It& b){return a.p==b.p;}
};
struct R {
    int* p;
    int* e;
    Trace* t;
    constexpr It begin(){return {p,t};}
    constexpr It end(){return {e,t};}
};
template<class T> concept CanSlide=requires(T& x){std::views::slide(x,3);};
"""
BODY="""
static_assert(std::ranges::forward_range<R>);
static_assert(!std::ranges::bidirectional_range<R>);
static_assert(!std::ranges::sized_range<R>);
static_assert(CanSlide<R> && !CanSlide<int>);
constexpr bool check(int n){
    Trace t;
    int a[5]={n,n+1,n+2,n+3,n+4};
    R r{a,a+5,&t};
    auto v=r | std::views::slide(3);
    if(t.increments!=0)return false;
    auto i=v.begin();
    if(t.increments!=2 || i==v.end())return false;
    auto j=v.begin();
    if(t.increments!=2 || i!=j)return false;
    auto first=*i;
    if(*first.begin()!=n || t.increments!=2)return false;
    ++i;
    if(t.increments!=4 || i==v.end() || *(*i).begin()!=n+1)return false;
    ++i;
    if(t.increments!=6 || i==v.end() || *(*i).begin()!=n+2)return false;
    ++i;
    if(t.increments!=8 || i!=v.end())return false;
    Trace z;
    R short_range{a,a+2,&z};
    auto e=short_range | std::views::slide(3);
    auto ei=e.begin();
    if(ei!=e.end() || z.increments!=2)return false;
    return e.begin()==e.end() && z.increments==2;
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
        src=d/'slide.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'slide.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,op in [('slide','std::views::slide(n,2)')]:
            bad=d/(name+'.cpp')
            bad.write_text(PREFIX+'void bad(){int n=3;(void)'+op+';}\n',encoding='ascii')
            r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and 'no viable function for the call' in r.stderr,(name,r.stderr)
        print('NATIVE_SDK_RANGES_SLIDE_PROBE_PASS')
if __name__=='__main__':
    main()
