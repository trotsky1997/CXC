# SPDX-License-Identifier: Apache-2.0
"""Actual packaged SDK ranges::iota algorithm operation instrumentation."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <numeric>
#include <iterator>
#if !defined(__cpp_lib_ranges_iota) || __cpp_lib_ranges_iota < 202202L
#error actual ranges iota algorithm SDK feature not enabled
#endif
struct Trace{int count=0;int kind[6]={};int value[6]={};};
struct Count{
    using difference_type=std::ptrdiff_t;
    Trace* t;
    int n;
    constexpr void record(int k)const{
        if(t->count<6){t->kind[t->count]=k;t->value[t->count]=n;}
        ++t->count;
    }
    constexpr Count& operator++(){record(2);++n;return *this;}
    constexpr void operator++(int){++*this;}
    constexpr operator int()const{record(1);return n;}
};
static_assert(std::weakly_incrementable<Count>);
template<class R> concept CanIota=requires(R& a,Count c){std::ranges::iota(a,c);};
static_assert(CanIota<int[3]>);
static_assert(!CanIota<const int[3]>);
constexpr bool check(int n){
    Trace t;
    int a[3]={};
    auto r=std::ranges::iota(a,Count{&t,n});
    if(r.out!=a+3 || r.value.n!=n+3 || t.count!=6)return false;
    for(int i=0;i<3;++i){
        if(a[i]!=n+i || t.kind[2*i]!=1 || t.kind[2*i+1]!=2 ||
           t.value[2*i]!=n+i || t.value[2*i+1]!=n+i)return false;
    }
    t=Trace{};
    auto e=std::ranges::iota(a,a,Count{&t,n+7});
    return e.out==a && e.value.n==n+7 && t.count==0 && a[0]==n;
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
    if not (a.cxx_include/'numeric').is_file() or not (a.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <numeric> and target c++config.h required')
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-std=c++23','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
             '-I'+str(a.target_include.resolve()),*('-I'+str(x.resolve()) for x in a.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'iota_probe.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'iota_probe.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        bad=d/'bad.cpp'
        bad.write_text(PREFIX+'void bad(){Trace t;const int a[2]={};(void)std::ranges::iota(a,Count{&t,1});}\n',encoding='ascii')
        r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
        assert r.returncode!=0 and ('no viable' in r.stderr or 'constraints' in r.stderr),r.stderr
        print('NATIVE_SDK_RANGES_IOTA_PROBE_PASS')
if __name__=='__main__':
    main()
