# SPDX-License-Identifier: Apache-2.0
"""Actual packaged C++23 SDK string append_range and assign_range."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <string>
#if !defined(__cpp_lib_containers_ranges) || __cpp_lib_containers_ranges < 202202L
#error actual containers_ranges SDK feature not enabled
#endif
struct Invalid {};
template<class R> concept CanRange=requires(std::string& s,R& r){s.append_range(r);s.assign_range(r);};
static_assert(CanRange<char[3]>);
static_assert(!CanRange<Invalid[3]>);
constexpr bool probe(char c){
    std::string s("ab");
    char a[3]={c,0,'z'};
    auto& r=s.append_range(a);
    if(&r!=&s || s.size()!=5 || s[0]!='a' || s[1]!='b' || s[2]!=c || s[3]!=0 || s[4]!='z' || s.c_str()[5]!=0)return false;
    char b[2]={'q',c};
    auto& t=s.assign_range(b);
    return &t==&s && s.size()==2 && s[0]=='q' && s[1]==c && s.c_str()[2]==0;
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
    if not (a.cxx_include/'string').is_file() or not (a.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <string> and target c++config.h required')
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-std=c++23','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
             '-I'+str(a.target_include.resolve()),*('-I'+str(x.resolve()) for x in a.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'string_range.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'string_range.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-L'+str(a.sdk_lib.resolve()),'-Wl,-rpath,'+str(a.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,op in [('wrong_append','void bad(){std::string v; Invalid a[2];v.append_range(a);}'),('wrong_assign','void bad(){std::string v; Invalid a[2];v.assign_range(a);}')]:
            bad=d/(name+'.cpp')
            bad.write_text(PREFIX+op+'\n',encoding='ascii')
            r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and ('no viable' in r.stderr or 'constraints' in r.stderr),(name,r.stderr)
        print('NATIVE_SDK_STRING_RANGE_PASS')
if __name__=='__main__':
    main()
