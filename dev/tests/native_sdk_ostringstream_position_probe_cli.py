# SPDX-License-Identifier: Apache-2.0
"""Actual packaged C++23 SDK ostringstream tellp seekp and state instrumentation."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <sstream>
#include <string>
#include <type_traits>
#include <utility>
static_assert(std::is_same_v<decltype(std::declval<std::ostringstream&>().tellp()),std::ostream::pos_type>);
static_assert(std::is_same_v<decltype(std::declval<std::ostringstream&>().str()),std::string>);
bool probe(int n){
    std::ostringstream out;
    std::streamoff pos[7]={};
    char c=n>0?'a':'b';
    pos[0]=out.tellp();
    out<<c<<42;
    pos[1]=out.tellp();
    std::string original=out.str();
    if(original.size()!=3 || original[0]!=c || original[1]!='4' || original[2]!='2')return false;
    out.seekp(1,std::ios::beg);
    pos[2]=out.tellp();
    out.put('x');
    pos[3]=out.tellp();
    std::string changed=out.str();
    if(changed.size()!=3 || changed[0]!=c || changed[1]!='x' || changed[2]!='2' || original[1]!='4')return false;
    out.seekp(0,std::ios::end);
    pos[4]=out.tellp();
    out.put('y');
    pos[5]=out.tellp();
    std::string final=out.str();
    if(final.size()!=4 || final[0]!=c || final[1]!='x' || final[2]!='2' || final[3]!='y')return false;
    out.seekp(-1,std::ios::beg);
    pos[6]=out.tellp();
    if(!out.fail() || out.str()!=final)return false;
    std::streamoff expected[7]={0,3,1,2,3,4,-1};
    for(int i=0;i<7;++i)if(pos[i]!=expected[i])return false;
    out.clear();
    out.seekp(0,std::ios::end);
    out.put('z');
    return out.good() && out.tellp()==std::streampos(5) && out.str().back()=='z';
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
    if not (a.cxx_include/'sstream').is_file() or not (a.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <sstream> and target c++config.h required')
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-std=c++20','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
             '-I'+str(a.target_include.resolve()),*('-I'+str(x.resolve()) for x in a.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'sstream.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'sstream.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-L'+str(a.sdk_lib.resolve()),'-Wl,-rpath,'+str(a.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        bad=d/'bad.cpp'
        bad.write_text(PREFIX+"void bad(){const std::ostringstream out;(void)out.tellp();}\n",encoding='ascii')
        r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
        assert r.returncode!=0 and ('no viable' in r.stderr or 'no matching' in r.stderr or 'const' in r.stderr),r.stderr
        print('NATIVE_SDK_OSTRINGSTREAM_POSITION_PROBE_PASS')
if __name__=='__main__':
    main()
