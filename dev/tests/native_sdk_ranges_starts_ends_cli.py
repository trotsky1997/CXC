# SPDX-License-Identifier: Apache-2.0
"""Actual packaged C++23 SDK starts_with and ends_with with projection."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <algorithm>
#include <ranges>
#if !defined(__cpp_lib_ranges_starts_ends_with) || __cpp_lib_ranges_starts_ends_with < 202106L
#error actual ranges starts_ends_with SDK feature not enabled
#endif
struct Item {int key;int val;};
struct Bad {void operator()()const{}};
template<class P> concept CanStart=requires(Item(&a)[3],int(&b)[2],P p){std::ranges::starts_with(a,b,std::ranges::equal_to{},p);};
template<class P> concept CanEnd=requires(Item(&a)[3],int(&b)[2],P p){std::ranges::ends_with(a,b,std::ranges::equal_to{},p);};
"""
BODY="""
static_assert(CanStart<decltype(&Item::key)> && !CanStart<Bad>);
static_assert(CanEnd<decltype(&Item::key)> && !CanEnd<Bad>);
constexpr bool check(int n){
    Item a[4]={{n,1},{n+1,2},{n+2,3},{n+3,4}};
    int head[2]={n,n+1};
    int tail[2]={n+2,n+3};
    int large[5]={n,n+1,n+2,n+3,n+4};
    if(!std::ranges::starts_with(a,head,std::ranges::equal_to{},&Item::key) ||
        std::ranges::starts_with(a,tail,std::ranges::equal_to{},&Item::key)) return false;
    if(!std::ranges::ends_with(a,tail,std::ranges::equal_to{},&Item::key) ||
        std::ranges::ends_with(a,head,std::ranges::equal_to{},&Item::key)) return false;
    if(std::ranges::starts_with(a,large,std::ranges::equal_to{},&Item::key) ||
        std::ranges::ends_with(a,large,std::ranges::equal_to{},&Item::key)) return false;
    auto empty_head=std::ranges::subrange(head,head);
    auto empty_a=std::ranges::subrange(a,a);
    return std::ranges::starts_with(a,empty_head,std::ranges::equal_to{},&Item::key) &&
        std::ranges::ends_with(a,empty_head,std::ranges::equal_to{},&Item::key) &&
        !std::ranges::starts_with(empty_a,head,std::ranges::equal_to{},&Item::key) &&
        !std::ranges::ends_with(empty_a,tail,std::ranges::equal_to{},&Item::key);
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
        src=d/'ranges_starts_ends.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'ranges_starts_ends.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-L'+str(a.sdk_lib.resolve()),'-Wl,-rpath,'+str(a.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,op in [('bad_start','std::ranges::starts_with(a,b,std::ranges::equal_to{},Bad{})'),('bad_end','std::ranges::ends_with(a,b,std::ranges::equal_to{},Bad{})')]:
            bad=d/(name+'.cpp')
            bad.write_text(PREFIX+'void bad(){Item a[2]={{1,1},{2,2}};int b[1]={1};(void)'+op+';}\n',encoding='ascii')
            r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and ('no viable function for the call' in r.stderr or 'no matching constructor' in r.stderr),(name,r.stderr)
        print('NATIVE_SDK_RANGES_STARTS_ENDS_PASS')
if __name__=='__main__':
    main()
