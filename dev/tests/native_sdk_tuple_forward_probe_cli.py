# SPDX-License-Identifier: Apache-2.0
"""Actual packaged SDK C++23 tuple forwarding and virtual-base contained value lifecycle instrumentation."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <tuple>
#include <utility>
#include <type_traits>
static_assert(std::is_same_v<decltype(std::forward_as_tuple(7)),std::tuple<int&&>>);
struct Trace{int live=0;int moves=0;int destroyed=0;};
struct X{int v;int value(){return v;}};
struct Y:virtual X {
    Trace* t;
    Y(Trace* tt,int n):X{n},t(tt){++t->live;}
    Y(const Y&)=delete;
    Y(Y&& y)noexcept:X{y.v},t(y.t){++t->live;++t->moves;y.v=-999;}
    ~Y(){--t->live;++t->destroyed;}
};
constexpr bool check_refs(int n){
    int a=n;
    auto refs=std::forward_as_tuple(a,static_cast<int&&>(a));
    static_assert(std::is_same_v<decltype(refs),std::tuple<int&,int&&>>);
    static_assert(std::is_same_v<decltype(std::get<1>(std::move(refs))),int&&>);
    std::get<0>(refs)=n+1;
    return &std::get<1>(refs)==&a && a==n+1;
}
static_assert(check_refs(7));
bool check(int n){
    Trace t;
    bool ok=check_refs(n);
    {
        Y source(&t,n);
        auto refs=std::forward_as_tuple(std::move(source));
        static_assert(std::is_same_v<decltype(refs),std::tuple<Y&&>>);
        if(&std::get<0>(refs)!=&source || t.live!=1 || t.moves!=0)return false;
        {
            std::tuple<Y> owned(std::get<0>(std::move(refs)));
            Y&& y=std::get<0>(std::move(owned));
            if(&y==&source || (y.*&X::value)()!=n || source.v!=-999 ||
               t.live!=2 || t.moves!=1 || t.destroyed!=0)return false;
        }
        ok=ok && t.live==1 && t.destroyed==1;
    }
    return ok && t.live==0 && t.destroyed==2 && t.moves==1;
}
"""
BODY="""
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
    if not (a.cxx_include/'tuple').is_file() or not (a.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <tuple> and target c++config.h required')
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-std=c++20','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
             '-I'+str(a.target_include.resolve()),*('-I'+str(x.resolve()) for x in a.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'tuple.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'tuple.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        bad=d/'bad.cpp'
        bad.write_text(PREFIX+"void bad(){std::tuple<int> t(3);(void)std::get<1>(t);}\n",encoding='ascii')
        r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
        assert r.returncode!=0 and ('static assertion' in r.stderr or 'no viable' in r.stderr or 'deleted' in r.stderr),r.stderr
        print('NATIVE_SDK_TUPLE_FORWARD_PROBE_PASS')
if __name__=='__main__':
    main()
