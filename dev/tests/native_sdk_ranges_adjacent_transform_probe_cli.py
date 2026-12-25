# SPDX-License-Identifier: Apache-2.0
"""Actual packaged SDK adjacent_transform overlapping-window instrumentation."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <ranges>
#if !defined(__cpp_lib_ranges_zip) || __cpp_lib_ranges_zip < 202110L
#error actual ranges adjacent transform SDK feature not enabled
#endif
struct Trace{int calls=0;int a[4]={};int b[4]={};int c[4]={};};
struct Sum{
    Trace* t;
    constexpr long operator()(int a,int b,int c)const{
        if(t->calls<4){t->a[t->calls]=a;t->b[t->calls]=b;t->c[t->calls]=c;}
        ++t->calls;return long(a)+b+c;
    }
};
struct Bad{};
template<class T,class F> concept CanAdjacentTransform=requires(T& x,F f){std::views::adjacent_transform<3>(x,f);};
static_assert(CanAdjacentTransform<int[5],Sum> && !CanAdjacentTransform<int[5],Bad>);
"""
BODY="""
constexpr bool check(int n){
    int a[5]={n,n+1,n+2,n+3,n+4};
    Trace t;
    auto v=a|std::views::adjacent_transform<3>(Sum{&t});
    auto i=v.begin();auto e=v.end();
    if(v.size()!=3 || t.calls!=0)return false;
    if(*i!=3L*n+3 || t.calls!=1 || t.a[0]!=a[0] || t.b[0]!=a[1] || t.c[0]!=a[2])return false;
    ++i;
    if(t.calls!=1 || i==e)return false;
    ++i;
    if(t.calls!=1 || i==e)return false;
    if(*i!=3L*n+9 || t.calls!=2 || t.a[1]!=a[2] || t.b[1]!=a[3] || t.c[1]!=a[4])return false;
    if(v.begin()[1]!=3L*n+6 || t.calls!=3 || t.a[2]!=a[1] || t.b[2]!=a[2] || t.c[2]!=a[3])return false;
    return ++i==e && t.calls==3;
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
        src=d/'adjacent_transform_probe.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'adjacent_transform_probe.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,op in [('range','std::views::adjacent_transform<3>(n,Sum{&t})'),('callable','std::views::adjacent_transform<3>(a,Bad{})')]:
            bad=d/(name+'.cpp')
            bad.write_text(PREFIX+'void bad(){Trace t;int n=3;int a[4]={0,1,2,3};(void)'+op+';}\n',encoding='ascii')
            r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and 'no viable function for the call' in r.stderr,(name,r.stderr)
        print('NATIVE_SDK_RANGES_ADJACENT_TRANSFORM_PROBE_PASS')
if __name__=='__main__':
    main()
