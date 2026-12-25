# SPDX-License-Identifier: Apache-2.0
"""Actual packaged SDK repeat_view storage and iteration instrumentation."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <ranges>
#include <type_traits>
#include <utility>
#if !defined(__cpp_lib_ranges_repeat) || __cpp_lib_ranges_repeat < 202207L
#error actual SDK repeat feature missing
#endif
struct Trace{int live=0;int copy=0;int move=0;int destroy=0;};
struct Item{
    Trace* t;
    int n;
    constexpr Item(Trace* tt,int nn):t(tt),n(nn){++t->live;}
    constexpr Item(const Item& x):t(x.t),n(x.n){++t->live;++t->copy;}
    constexpr Item(Item&& x):t(x.t),n(x.n){++t->live;++t->move;}
    constexpr ~Item(){--t->live;++t->destroy;}
};
struct Immobile { Immobile()=default; Immobile(const Immobile&)=delete; Immobile(Immobile&&)=delete; };
template<class T> concept CanRepeat=requires(T&& t){std::views::repeat(static_cast<T&&>(t),3);};
static_assert(CanRepeat<Item>);
static_assert(!CanRepeat<Immobile>);
constexpr bool check(int n){
    Trace t;
    {
        Item source(&t,n);
        {
            auto r=std::views::repeat(source,3);
            auto i=r.begin();
            static_assert(std::is_same_v<decltype(*i),const Item&>);
            if(t.live!=2 || t.copy!=1 || t.move!=0 || t.destroy!=0 || r.size()!=3)return false;
            const Item* first=&*i;
            if(first==&source || first->n!=n || &i[2]!=first)return false;
            ++i;
            if(&*i!=first || (*i).n!=n)return false;
            ++i;
            if(&*i!=first)return false;
            ++i;
            if(i!=r.end() || t.copy!=1 || t.move!=0 || t.destroy!=0)return false;
        }
        if(t.live!=1 || t.destroy!=1)return false;
    }
    return t.live==0 && t.destroy==2 && t.copy==1 && t.move==0;
}
static_assert(check(7));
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
    if not (a.cxx_include/'ranges').is_file() or not (a.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <ranges> and target c++config.h required')
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-std=c++23','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
             '-I'+str(a.target_include.resolve()),*('-I'+str(x.resolve()) for x in a.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'repeat_probe.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'repeat_probe.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        bad=d/'bad.cpp'
        bad.write_text(PREFIX+'void bad(){Immobile t;(void)std::views::repeat(std::move(t),3);}\n',encoding='ascii')
        r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
        assert r.returncode!=0 and ('no viable' in r.stderr or 'constraints' in r.stderr),r.stderr
        print('NATIVE_SDK_RANGES_REPEAT_PROBE_PASS')
if __name__=='__main__':
    main()
