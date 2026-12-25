# SPDX-License-Identifier: Apache-2.0
"""Actual packaged C++23 SDK string and string_view contains."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <string>
#include <string_view>
#if !defined(__cpp_lib_string_contains) || __cpp_lib_string_contains < 202011L
#error actual contains SDK feature not enabled
#endif
struct Bad {};
template<class T> concept CanContain=requires(T x, Bad b){x.contains(b);};
"""
BODY="""
static_assert(!CanContain<std::string> && !CanContain<std::string_view>);
static_assert(__is_same(decltype(std::string_view{}.contains('x')),bool));
constexpr bool check(char x){
    const char data[]={x,'B','\0','C','D','\0'};
    std::string s(data,5);
    std::string_view v(s.data(),s.size());
    const char match[]={'B','\0','C'};
    const std::string_view part(match,3);
    if(!s.contains(part) || !v.contains(part) || !s.contains(x) ||
        !v.contains('D') || !s.contains("CD") || !v.contains("CD")) return false;
    if(s.contains("BC") || v.contains("BC") || s.contains("ZZ") || v.contains("ZZ")) return false;
    if(!s.contains("") || !v.contains(std::string_view{}) ||
        !s.contains('\0') || !v.contains('\0')) return false;
    s[3]='E';
    if(s.contains("CD") || v.contains("CD") || !s.contains("ED") || !v.contains("ED")) return false;
    std::string empty;
    return empty.contains("") && !empty.contains('x') &&
        std::string_view{}.contains("") && !std::string_view{}.contains('x');
}
static_assert(check('A'));
extern "C" int exercise(int n){return check(char('A'+(n&1)))?0:1;}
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
    if not (a.cxx_include/'string').is_file() or not (a.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <string> and target c++config.h required')
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-std=c++23','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
             '-I'+str(a.target_include.resolve()),*('-I'+str(x.resolve()) for x in a.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'contains.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'contains.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-L'+str(a.sdk_lib.resolve()),'-Wl,-rpath,'+str(a.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,op in [('string','s.contains(Bad{})'),('view','std::string_view{}.contains(Bad{})')]:
            bad=d/(name+'.cpp')
            bad.write_text(PREFIX+'void bad(){std::string s;(void)'+op+';}\n',encoding='ascii')
            r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and ('no viable function for the call' in r.stderr or 'conversion' in r.stderr or 'convert' in r.stderr or 'static assertion' in r.stderr),(name,r.stderr)
        print('NATIVE_SDK_STRING_CONTAINS_PASS')
if __name__=='__main__':
    main()
