# SPDX-License-Identifier: Apache-2.0
"""Actual packaged SDK as_rvalue move lifecycle instrumentation."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <ranges>
#if !defined(__cpp_lib_ranges_as_rvalue) || __cpp_lib_ranges_as_rvalue < 202207L
#error actual ranges as_rvalue SDK feature not enabled
#endif
struct Trace{int moves=0,live=0,dead=0;int values[3]={};};
struct Move {
    Trace* t;int n;
    constexpr Move(Trace& x,int v):t(&x),n(v){++t->live;}
    Move(const Move&)=delete;
    constexpr Move(Move&& x):t(x.t),n(x.n){
        if(t->moves<3)t->values[t->moves]=n;
        ++t->moves;++t->live;x.n=-99;
    }
    constexpr ~Move(){++t->dead;--t->live;}
};
using V=decltype(std::declval<Move(&)[3]>() | std::views::as_rvalue);
template<class T> concept CanView=requires(T& x){std::views::as_rvalue(x);};
static_assert(__is_same(std::ranges::range_reference_t<V>,Move&&));
static_assert(CanView<Move[3]> && !CanView<int>);
"""
BODY="""
constexpr bool check(int n){
    Trace t;
    {
        Move a[3]={Move(t,n),Move(t,n+1),Move(t,n+2)};
        auto v=a|std::views::as_rvalue;
        auto&& ref=*v.begin();
        if(t.moves!=0 || t.live!=3 || t.dead!=0 || &ref!=&a[0] || ref.n!=n)return false;
        auto i=v.begin();++i;
        if(t.moves!=0 || (*i).n!=n+1)return false;
        int j=0;
        for(Move x:v){
            if(x.n!=n+j || t.moves!=j+1 || t.live!=4 || t.dead!=j)return false;
            ++j;
        }
        if(j!=3 || t.moves!=3 || t.live!=3 || t.dead!=3 || a[0].n!=-99 || a[1].n!=-99 || a[2].n!=-99)return false;
        for(int k=0;k<3;++k)if(t.values[k]!=n+k)return false;
    }
    return t.moves==3 && t.live==0 && t.dead==6;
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
        src=d/'as_rvalue_probe.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'as_rvalue_probe.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,op in [('as_rvalue','std::views::as_rvalue(n)')]:
            bad=d/(name+'.cpp')
            bad.write_text(PREFIX+'void bad(){int n=3;(void)'+op+';}\n',encoding='ascii')
            r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and 'no viable function for the call' in r.stderr,(name,r.stderr)
        print('NATIVE_SDK_RANGES_AS_RVALUE_PROBE_PASS')
if __name__=='__main__':
    main()
