# SPDX-License-Identifier: Apache-2.0
"""Actual packaged C++23 SDK find_last algorithms with projection."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <algorithm>
#include <ranges>
#if !defined(__cpp_lib_ranges_find_last) || __cpp_lib_ranges_find_last < 202207L
#error actual ranges find_last SDK feature not enabled
#endif
struct Item {int key;int val;};
struct IsEven {constexpr bool operator()(int x)const{return x%2==0;}};
struct Bad {void operator()()const{}};
template<class F> concept CanFindLast=requires(int(&a)[3],F f){std::ranges::find_last_if(a,f);};
"""
BODY="""
static_assert(CanFindLast<IsEven> && !CanFindLast<Bad>);
constexpr bool check(int n){
    Item a[5]={{1,n},{2,n+1},{1,n+2},{4,n+3},{3,n+4}};
    auto r=std::ranges::find_last(a,1,&Item::key);
    if(r.begin()!=a+2 || r.end()!=a+5 || r.size()!=3) return false;
    r.begin()->val=n+10;
    if(a[2].val!=n+10) return false;
    auto even=std::ranges::find_last_if(a,IsEven{},&Item::key);
    if(even.begin()!=a+3 || even.end()!=a+5) return false;
    auto odd=std::ranges::find_last_if_not(a,IsEven{},&Item::key);
    if(odd.begin()!=a+4 || odd.end()!=a+5) return false;
    auto missing=std::ranges::find_last(a,9,&Item::key);
    if(!missing.empty() || missing.begin()!=a+5) return false;
    auto empty=std::ranges::find_last(a,a,1,&Item::key);
    return empty.empty() && empty.begin()==a && empty.end()==a;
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
    p.add_argument('--sdk-lib',required=True,type=Path)
    a=p.parse_args()
    if not (a.sdk_lib/'libstdc++.so').is_file():
        p.error('actual SDK libstdc++.so required')
    if not (a.cxx_include/'algorithm').is_file() or not (a.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <algorithm> and target c++config.h required')
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-std=c++23','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
             '-I'+str(a.target_include.resolve()),*('-I'+str(x.resolve()) for x in a.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'ranges_find_last.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'ranges_find_last.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-L'+str(a.sdk_lib.resolve()),'-Wl,-rpath,'+str(a.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,op in [('bad_callable','std::ranges::find_last_if(a,Bad{})')]:
            bad=d/(name+'.cpp')
            bad.write_text(PREFIX+'void bad(){int a[2]={1,2};(void)'+op+';}\n',encoding='ascii')
            r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and ('no viable function for the call' in r.stderr or 'no matching constructor' in r.stderr),(name,r.stderr)
        print('NATIVE_SDK_RANGES_FIND_LAST_PASS')
if __name__=='__main__':
    main()
