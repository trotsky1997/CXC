# SPDX-License-Identifier: Apache-2.0
"""Actual packaged SDK C++23 compare categories and defaulted spaceship instrumentation."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <compare>
#include <type_traits>
static_assert((3<=>4)==std::strong_ordering::less);
static_assert((0.0<=>0.0)==std::partial_ordering::equivalent);
static_assert(std::three_way_comparable<int>);
struct Trace {
    int count=0;int which[3]={};
    constexpr void add(int n){if(count<3)which[count]=n;++count;}
};
struct Strong {
    Trace* t;int which;int n;
    constexpr std::strong_ordering operator<=>(const Strong& b)const{
        t->add(which);return n<=>b.n;
    }
    constexpr bool operator==(const Strong& b)const{return n==b.n;}
};
struct Partial {
    Trace* t;int which;int n;bool unordered;
    constexpr std::partial_ordering operator<=>(const Partial& b)const{
        t->add(which);
        if(unordered || b.unordered)return std::partial_ordering::unordered;
        return n<=>b.n;
    }
    constexpr bool operator==(const Partial& b)const{return !unordered&&!b.unordered&&n==b.n;}
};
struct Key {
    Strong first;
    Partial middle;
    Strong last;
    constexpr auto operator<=>(const Key&)const=default;
};
static_assert(std::is_same_v<decltype(std::declval<Key>()<=>std::declval<Key>()),std::partial_ordering>);
constexpr bool check(int n){
    Trace t;
    Key a{{&t,1,n},{&t,2,n,false},{&t,3,n}};
    Key b{{&t,1,n+1},{&t,2,n,true},{&t,3,n}};
    if((a<=>b)!=std::partial_ordering::less || t.count!=1 || t.which[0]!=1)return false;
    t=Trace{}; b.first.n=n;
    if((a<=>b)!=std::partial_ordering::unordered || t.count!=2 || t.which[0]!=1 || t.which[1]!=2)return false;
    t=Trace{}; b.middle.unordered=false; b.last.n=n-1;
    if((a<=>b)!=std::partial_ordering::greater || t.count!=3 || t.which[0]!=1 || t.which[1]!=2 || t.which[2]!=3)return false;
    t=Trace{}; b.last.n=n;
    return (a<=>b)==std::partial_ordering::equivalent && t.count==3;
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
    if not (a.cxx_include/'compare').is_file() or not (a.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <compare> and target c++config.h required')
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-std=c++20','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
             '-I'+str(a.target_include.resolve()),*('-I'+str(x.resolve()) for x in a.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'compare.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'compare.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        bad=d/'bad.cpp'
        bad.write_text(PREFIX+"struct NoCompare{}; struct Bad{NoCompare x;auto operator<=>(const Bad&)const=default;}; void bad(){Bad a,b;(void)(a<=>b);}\n",encoding='ascii')
        r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
        assert r.returncode!=0 and ('deleted' in r.stderr or 'no viable' in r.stderr),r.stderr
        print('NATIVE_SDK_COMPARE_PROBE_PASS')
if __name__=='__main__':
    main()
