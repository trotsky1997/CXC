# SPDX-License-Identifier: Apache-2.0
"""Actual packaged C++23 SDK string resize_and_overwrite bounded callback."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <string>
#if !defined(__cpp_lib_string_resize_and_overwrite) || __cpp_lib_string_resize_and_overwrite < 202110L
#error actual string resize_and_overwrite SDK feature not enabled
#endif
struct Bad {};
"""
BODY="""
constexpr bool check(char x){
    std::string s="old";
    int calls=0;
    s.resize_and_overwrite(6,[&](char* p,std::size_t n) {
        ++calls;
        if(n<4) return std::size_t(0);
        p[0]=x;p[1]='B';p[2]='C';p[3]='D';
        return std::size_t(3);
    });
    if(calls!=1 || s.size()!=3 || s[0]!=x || s[1]!='B' || s[2]!='C' || s.c_str()[3]!=0) return false;
    s.resize_and_overwrite(40,[&](char* p,std::size_t n) {
        ++calls;
        if(n<40) return std::size_t(0);
        for(std::size_t i=0;i<40;++i) p[i]=char('A'+i%26);
        return std::size_t(37);
    });
    if(calls!=2 || s.size()!=37 || s[0]!='A' || s[36]!='K' || s.c_str()[37]!=0) return false;
    s.resize_and_overwrite(1,[](char*,std::size_t){return std::size_t(0);});
    return s.empty() && s.c_str()[0]==0;
}
static_assert(check('X'));
extern "C" int exercise(int n){return check(char('A'+(n&7)))?0:1;}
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
        src=d/'resize_overwrite.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'resize_overwrite.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-L'+str(a.sdk_lib.resolve()),'-Wl,-rpath,'+str(a.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,op in [('return_type','s.resize_and_overwrite(2,[](char*,std::size_t){return Bad{};})')]:
            bad=d/(name+'.cpp')
            bad.write_text(PREFIX+'void bad(){std::string s;(void)'+op+';}\n',encoding='ascii')
            r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and ('no viable function for the call' in r.stderr or 'conversion' in r.stderr or 'convert' in r.stderr or 'static assertion' in r.stderr),(name,r.stderr)
        print('NATIVE_SDK_STRING_RESIZE_OVERWRITE_PASS')
if __name__=='__main__':
    main()
