# SPDX-License-Identifier: Apache-2.0
"""Actual packaged C++23 SDK recursive std::function string substr dispatch instrumentation."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <functional>
#include <string>
#include <type_traits>
using F=std::function<bool(const std::string&,const std::string&)>;
static_assert(std::is_same_v<F::result_type,bool>);
struct Trace {int count=0;int a[4]={};int b[4]={};};
bool probe(int n){
    F f;
    Trace t;
    if(f)return false;
    f=[&f,&t](const std::string& a,const std::string& b)->bool{
        if(t.count<4){t.a[t.count]=int(a.size());t.b[t.count]=int(b.size());}
        ++t.count;
        if(a.empty() || b.empty())return a.empty()&&b.empty();
        if(a.front()!=b.front())return false;
        return f(a.substr(1),b.substr(1));
    };
    if(!f)return false;
    std::string x=n>0?"abc":"xyz";
    if(!f(x,x) || t.count!=4)return false;
    for(int i=0;i<4;++i)if(t.a[i]!=3-i || t.b[i]!=3-i)return false;
    t=Trace{};
    std::string mismatch=x;
    mismatch[1]='!';
    if(f(x,mismatch) || t.count!=2 || t.a[0]!=3 || t.a[1]!=2 || t.b[0]!=3 || t.b[1]!=2)return false;
    t=Trace{};
    F copy=f;
    if(!copy(x,x) || t.count!=4)return false;
    copy=nullptr; f=nullptr;
    if(copy || f)return false;
    try{(void)f(x,x);}catch(const std::bad_function_call&){return t.count==4;}
    return false;
}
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
    if not (a.cxx_include/'functional').is_file() or not (a.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <functional> and target c++config.h required')
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-std=c++20','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
             '-I'+str(a.target_include.resolve()),*('-I'+str(x.resolve()) for x in a.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'function.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'function.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-L'+str(a.sdk_lib.resolve()),'-Wl,-rpath,'+str(a.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        bad=d/'bad.cpp'
        bad.write_text(PREFIX+"void bad(){F f;f(1,2);}\n",encoding='ascii')
        r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
        assert r.returncode!=0 and ('no viable' in r.stderr or 'no matching' in r.stderr),r.stderr
        print('NATIVE_SDK_FUNCTION_RECURSIVE_PROBE_PASS')
if __name__=='__main__':
    main()
