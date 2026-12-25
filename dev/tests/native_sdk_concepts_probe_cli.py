# SPDX-License-Identifier: Apache-2.0
"""Actual packaged SDK C++23 concept subsumption overload selection instrumentation."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <concepts>
#if !defined(__cpp_concepts) || __cpp_concepts < 201907L
#error actual concepts language feature missing
#endif
struct Base {};
struct Derived:Base{};
struct Private:private Base{};
static_assert(std::same_as<int,int> && !std::same_as<const int,int>);
static_assert(std::derived_from<Derived,Base> && !std::derived_from<Private,Base>);
static_assert(std::convertible_to<int,long> && std::regular<int>);
static_assert(std::integral<int> && std::signed_integral<int>);
static_assert(std::integral<unsigned> && !std::signed_integral<unsigned>);
static_assert(!std::integral<double>);
struct Trace{
    int count=0;int chosen[4]={};
    constexpr int record(int k){if(count<4)chosen[count]=k;++count;return k;}
};
template<class T> constexpr int select(T,Trace& t){return t.record(1);}
template<std::integral T> constexpr int select(T,Trace& t){return t.record(2);}
template<std::signed_integral T> constexpr int select(T,Trace& t){return t.record(3);}
template<std::unsigned_integral T> constexpr int select(T,Trace& t){return t.record(4);}
template<std::signed_integral T> constexpr int only_signed(T){return 7;}
template<class T> concept CanSelect=requires(T x){only_signed(x);};
static_assert(CanSelect<int> && !CanSelect<unsigned> && !CanSelect<double>);
constexpr bool check(int n){
    Trace t;
    if(select(n,t)!=3 || select(static_cast<unsigned>(n),t)!=4 ||
       select(double(n),t)!=1 || select(true,t)!=4)return false;
    return t.count==4 && t.chosen[0]==3 && t.chosen[1]==4 &&
        t.chosen[2]==1 && t.chosen[3]==4;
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
    if not (a.cxx_include/'concepts').is_file() or not (a.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <concepts> and target c++config.h required')
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-std=c++20','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
             '-I'+str(a.target_include.resolve()),*('-I'+str(x.resolve()) for x in a.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'concepts.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'concepts.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        bad=d/'bad.cpp'
        bad.write_text(PREFIX+"int bad(){return only_signed(1u);}\n",encoding='ascii')
        r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
        assert r.returncode!=0 and ('no viable' in r.stderr or 'constraints' in r.stderr),r.stderr
        print('NATIVE_SDK_CONCEPTS_PROBE_PASS')
if __name__=='__main__':
    main()
