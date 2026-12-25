# SPDX-License-Identifier: Apache-2.0
"""Actual packaged C++23 SDK explicit string_view contiguous range constructor."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <string_view>
#include <array>
#include <type_traits>
using R=std::array<char,3>;
using Bad=std::array<int,3>;
static_assert(std::is_constructible_v<std::string_view,R&>);
static_assert(!std::is_convertible_v<R&,std::string_view>);
static_assert(!std::is_constructible_v<std::string_view,Bad&>);
static_assert(!std::is_constructible_v<std::string_view,decltype(nullptr)>);
constexpr bool probe(char c){
    R a{c,0,'z'};
    std::string_view v(a);
    if(v.size()!=3 || v.data()!=a.data() || v[0]!=c || v[1]!=0 || v[2]!='z')return false;
    a[2]='q';
    return v[2]=='q' && v.size()==3;
}
static_assert(probe('x'));
"""
BODY="""
extern "C" int exercise(int n){return probe(static_cast<char>('a'+(n&7)))?0:1;}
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
    if not (a.cxx_include/'string_view').is_file() or not (a.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <string_view> and target c++config.h required')
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-std=c++23','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
             '-I'+str(a.target_include.resolve()),*('-I'+str(x.resolve()) for x in a.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'string_view_range_ctor.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'string_view_range_ctor.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-L'+str(a.sdk_lib.resolve()),'-Wl,-rpath,'+str(a.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,op in [('implicit','void bad(){R a{};std::string_view v=a;}'),('wrong_element','void bad(){Bad a{};std::string_view v(a);}'),('nullptr','void bad(){std::string_view v(nullptr);}')]:
            bad=d/(name+'.cpp')
            bad.write_text(PREFIX+op+'\n',encoding='ascii')
            r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and ('no viable' in r.stderr or 'constraints' in r.stderr or 'deleted' in r.stderr or 'no matching constructor' in r.stderr or 'conversion' in r.stderr),(name,r.stderr)
        print('NATIVE_SDK_STRING_VIEW_RANGE_CTOR_PASS')
if __name__=='__main__':
    main()
