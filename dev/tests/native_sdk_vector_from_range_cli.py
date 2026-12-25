# SPDX-License-Identifier: Apache-2.0
"""Actual packaged C++23 SDK vector from_range construction."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <vector>
#include <ranges>
#include <type_traits>
#if !defined(__cpp_lib_containers_ranges) || __cpp_lib_containers_ranges < 202202L
#error actual containers_ranges SDK feature not enabled
#endif
struct Invalid {};
static_assert(std::is_constructible_v<std::vector<int>,std::from_range_t,int(&)[3]>);
static_assert(!std::is_constructible_v<std::vector<int>,std::from_range_t,Invalid(&)[3]>);
constexpr bool probe(int n){
    int a[3]={n,n+1,n+2};
    std::vector v(std::from_range,a);
    static_assert(std::is_same_v<decltype(v),std::vector<int>>);
    if(v.size()!=3 || v[0]!=n || v[2]!=n+2)return false;
    a[0]=n+9;
    if(v[0]!=n)return false;
    auto selected=a|std::views::filter([n](int x){return x<n+3;});
    std::vector<int> w(std::from_range,selected);
    if(w.size()!=2 || w[0]!=n+1 || w[1]!=n+2)return false;
    std::vector<int> z(std::from_range,a|std::views::take(0));
    return z.empty();
}
static_assert(probe(13));
"""
BODY="""
extern "C" int exercise(int n){return probe(n)?0:1;}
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
    if not (a.cxx_include/'vector').is_file() or not (a.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <vector> and target c++config.h required')
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-std=c++23','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
             '-I'+str(a.target_include.resolve()),*('-I'+str(x.resolve()) for x in a.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'vector_from_range.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'vector_from_range.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-L'+str(a.sdk_lib.resolve()),'-Wl,-rpath,'+str(a.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,op in [('wrong_element','void bad(){Invalid a[2];std::vector<int> v(std::from_range,a);}')]:
            bad=d/(name+'.cpp')
            bad.write_text(PREFIX+op+'\n',encoding='ascii')
            r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and ('no viable' in r.stderr or 'constraints' in r.stderr or 'no matching constructor' in r.stderr),(name,r.stderr)
        print('NATIVE_SDK_VECTOR_FROM_RANGE_PASS')
if __name__=='__main__':
    main()
