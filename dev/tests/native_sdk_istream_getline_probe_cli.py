# SPDX-License-Identifier: Apache-2.0
"""Actual packaged C++23 SDK istream getline EOF and extraction instrumentation."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <istream>
#include <string>
#include <type_traits>
#include <utility>
static_assert(std::is_same_v<decltype(std::getline(std::declval<std::istream&>(),std::declval<std::string&>())),std::istream&>);
struct Buffer:std::streambuf {
    char input[5]={};
    char consumed[5]={};
    int pos=0;
    int eof_reads=0;
    explicit Buffer(char initial){input[0]=initial;input[1]='\\n';input[2]='\\n';input[3]='b';input[4]='c';}
    int_type underflow()override{
        if(pos==5){++eof_reads;return traits_type::eof();}
        return traits_type::to_int_type(input[pos]);
    }
    int_type uflow()override{
        if(pos==5){++eof_reads;return traits_type::eof();}
        consumed[pos]=input[pos];
        return traits_type::to_int_type(input[pos++]);
    }
};
bool probe(int n){
    char initial=n>0?'a':'z';
    Buffer b(initial);
    std::istream is(&b);
    std::string line="old";
    if(!std::getline(is,line) || line.size()!=1 || line[0]!=initial ||
       b.pos!=2 || !is.good())return false;
    if(!std::getline(is,line) || !line.empty() || b.pos!=3 || !is.good())return false;
    if(!std::getline(is,line) || line!="bc" || b.pos!=5 || !is.eof() || is.fail() || b.eof_reads==0)return false;
    if(std::getline(is,line) || !is.eof() || !is.fail() || b.pos!=5)return false;
    for(int i=0;i<5;++i)if(b.input[i]!=b.consumed[i])return false;
    return true;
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
    if not (a.cxx_include/'istream').is_file() or not (a.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <istream> and target c++config.h required')
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-std=c++20','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
             '-I'+str(a.target_include.resolve()),*('-I'+str(x.resolve()) for x in a.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'istream.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'istream.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-L'+str(a.sdk_lib.resolve()),'-Wl,-rpath,'+str(a.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        bad=d/'bad.cpp'
        bad.write_text(PREFIX+"void bad(std::istream& in){const std::string line;std::getline(in,line);}\n",encoding='ascii')
        r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
        assert r.returncode!=0 and ('no viable' in r.stderr or 'no matching' in r.stderr),r.stderr
        print('NATIVE_SDK_ISTREAM_GETLINE_PROBE_PASS')
if __name__=='__main__':
    main()
