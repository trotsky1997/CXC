# SPDX-License-Identifier: Apache-2.0
"""Actual packaged SDK C++23 optional rvalue monadic and_then move-only lifecycle instrumentation."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <optional>
#include <utility>
#if !defined(__cpp_lib_optional) || __cpp_lib_optional < 202110L
#error actual monadic optional SDK feature not enabled
#endif

struct Trace{int live=0;int moved=0;int destroyed=0;int calls=0;};
struct Item{
    Trace* t;
    int n;
    constexpr Item(Trace* p,int v):t(p),n(v){++t->live;}
    Item(const Item&)=delete;
    constexpr Item(Item&& x):t(x.t),n(x.n){++t->live;++t->moved;x.n=-999;}
    constexpr ~Item(){--t->live;++t->destroyed;}
};
using O=std::optional<Item>;

"""
BODY="""

constexpr bool check(int n){
    Trace t;
    {
        O x(std::in_place,&t,n), none;
        if(t.live!=1 || t.moved!=0)return false;
        auto chain=[&](Item&& item)->std::optional<int>{
            ++t.calls;
            Item moved(std::move(item));
            return moved.n+2;
        };
        auto y=std::move(x).and_then(chain);
        if(!y || *y!=n+2 || !x || x->n!=-999 || t.calls!=1 ||
           t.live!=1 || t.moved!=1 || t.destroyed!=1)return false;
        auto missing=std::move(none).and_then(chain);
        if(missing || none || t.calls!=1 || t.live!=1 || t.moved!=1)return false;
    }
    return t.live==0 && t.destroyed==2;
}
static_assert(check(3) && check(-5));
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
    if not (a.cxx_include/'optional').is_file() or not (a.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <optional> and target c++config.h required')
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-std=c++23','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
             '-I'+str(a.target_include.resolve()),*('-I'+str(x.resolve()) for x in a.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'optional.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'optional.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        bad=d/'bad.cpp'
        bad.write_text(PREFIX+'void bad(O& x){(void)std::move(x).and_then([](Item&& n){return n.n;});}\n',encoding='ascii')
        r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
        assert r.returncode!=0 and ('static assertion' in r.stderr or 'no viable function for the call' in r.stderr),r.stderr
        print('NATIVE_SDK_OPTIONAL_RVALUE_PROBE_PASS')
if __name__=='__main__':
    main()
