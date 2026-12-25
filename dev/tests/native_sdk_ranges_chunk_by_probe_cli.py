# SPDX-License-Identifier: Apache-2.0
"""Actual packaged SDK chunk_by cached begin instrumentation."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <ranges>
#if !defined(__cpp_lib_ranges_chunk_by) || __cpp_lib_ranges_chunk_by < 202202L
#error actual ranges chunk_by SDK feature not enabled
#endif
struct Trace{int calls=0;int left[4]={};int right[4]={};};
struct Nondecreasing{
    Trace* t;
    constexpr bool operator()(int a,int b)const{
        if(t->calls<4){t->left[t->calls]=a;t->right[t->calls]=b;}
        ++t->calls;return a<=b;
    }
};
struct Bad{constexpr bool operator()(int)const{return true;}};
template<class T,class P> concept CanChunkBy=requires(T& x,P p){std::views::chunk_by(x,p);};
static_assert(CanChunkBy<int[5],Nondecreasing> && !CanChunkBy<int[5],Bad>);
"""
BODY="""
constexpr bool check(int n){
    int a[5]={n+1,n+2,n,n+3,n+1};
    Trace t;
    auto v=a|std::views::chunk_by(Nondecreasing{&t});
    if(t.calls!=0)return false;
    auto i=v.begin();
    if(t.calls!=2 || (*i).size()!=2 || t.left[0]!=a[0] || t.right[0]!=a[1] ||
       t.left[1]!=a[1] || t.right[1]!=a[2])return false;
    auto again=v.begin();
    if(again!=i || t.calls!=2 || (*again).size()!=2)return false;
    ++i;
    if(t.calls!=4 || (*i).size()!=2 || t.left[2]!=a[2] || t.right[2]!=a[3] ||
       t.left[3]!=a[3] || t.right[3]!=a[4])return false;
    ++i;
    if(t.calls!=4 || (*i).size()!=1 || *(*i).begin()!=a[4])return false;
    return ++i==v.end() && t.calls==4;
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
        src=d/'chunk_by_probe.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'chunk_by_probe.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,op in [('range','std::views::chunk_by(n,Nondecreasing{&t})'),('predicate','std::views::chunk_by(a,Bad{})')]:
            bad=d/(name+'.cpp')
            bad.write_text(PREFIX+'void bad(){Trace t;int n=3;int a[4]={0,1,2,3};(void)'+op+';}\n',encoding='ascii')
            r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and 'no viable function for the call' in r.stderr,(name,r.stderr)
        print('NATIVE_SDK_RANGES_CHUNK_BY_PROBE_PASS')
if __name__=='__main__':
    main()
