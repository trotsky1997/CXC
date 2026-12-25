# SPDX-License-Identifier: Apache-2.0
"""Actual packaged C++23 SDK ranges::to vector materialization."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <ranges>
#include <vector>
#if !defined(__cpp_lib_ranges_to_container) || __cpp_lib_ranges_to_container < 202202L
#error actual ranges to SDK feature not enabled
#endif
using V=std::vector<int>;
"""
BODY="""
constexpr bool check(int n){
    int a[4]={n,n+1,n+2,n+3};
    auto transformed=a | std::views::transform([](int x){return x+5;});
    auto v=std::ranges::to<V>(transformed);
    static_assert(__is_same(decltype(v),V));
    if(v.size()!=4 || v[0]!=n+5 || v[3]!=n+8) return false;
    auto sub=a | std::views::drop(1) | std::views::take(2);
    auto w=sub | std::ranges::to<V>();
    if(w.size()!=2 || w[0]!=n+1 || w[1]!=n+2) return false;
    v[0]=n+10;
    auto empty=a | std::views::take(0) | std::ranges::to<V>();
    return a[0]==n && v[0]==n+10 && empty.empty();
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
    if not (a.cxx_include/'ranges').is_file() or not (a.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <ranges> and target c++config.h required')
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-std=c++23','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
             '-I'+str(a.target_include.resolve()),*('-I'+str(x.resolve()) for x in a.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'ranges_to.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'ranges_to.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-L'+str(a.sdk_lib.resolve()),'-Wl,-rpath,'+str(a.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,op in [('view_target','std::ranges::to<std::ranges::ref_view<int[2]>>(a)')]:
            bad=d/(name+'.cpp')
            bad.write_text(PREFIX+'void bad(){int a[2]={1,2};(void)'+op+';}\n',encoding='ascii')
            r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and ('no viable function for the call' in r.stderr or 'no matching constructor' in r.stderr),(name,r.stderr)
        print('NATIVE_SDK_RANGES_TO_PASS')
if __name__=='__main__':
    main()
