# SPDX-License-Identifier: Apache-2.0
"""Actual packaged C++23 SDK ostreambuf_iterator and stream output operation instrumentation."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <ostream>
#include <iterator>
#include <type_traits>
static_assert(std::is_same_v<std::ostreambuf_iterator<char>::char_type,char>);
struct Buffer:std::streambuf{
    char bytes[6]={};
    int used=0;
    int calls=0;
    int flushes=0;
    bool reject=false;
    int_type overflow(int_type c) override{
        ++calls;
        if(reject || traits_type::eq_int_type(c,traits_type::eof()))return traits_type::eof();
        if(used>=6)return traits_type::eof();
        bytes[used++]=traits_type::to_char_type(c);
        return c;
    }
    int sync() override{++flushes;return 0;}
};
bool probe(int n){
    Buffer b;
    std::ostream os(&b);
    std::ostreambuf_iterator<char> it(os);
    char initial=n>0?'a':'b';
    *it++=initial;
    *it++='c';
    if(it.failed() || b.calls!=2 || b.used!=2 || b.flushes!=0)return false;
    os.put('d');
    os << std::endl;
    if(!os.good() || b.calls!=4 || b.used!=4 || b.flushes!=1)return false;
    if(b.bytes[0]!=initial || b.bytes[1]!='c' || b.bytes[2]!='d' || b.bytes[3]!='\\n')return false;
    b.reject=true;
    *it='e';
    if(!it.failed() || b.calls!=5 || b.used!=4)return false;
    os.put('f');
    return os.bad() && b.calls==6 && b.used==4 && b.flushes==1;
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
    if not (a.cxx_include/'ostream').is_file() or not (a.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <ostream> and target c++config.h required')
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-std=c++20','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
             '-I'+str(a.target_include.resolve()),*('-I'+str(x.resolve()) for x in a.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'ostream.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'ostream.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-L'+str(a.sdk_lib.resolve()),'-Wl,-rpath,'+str(a.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        bad=d/'bad.cpp'
        bad.write_text(PREFIX+"void bad(){Buffer b;std::ostream a(&b);std::ostream c(a);}\n",encoding='ascii')
        r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
        assert r.returncode!=0 and ('deleted' in r.stderr or 'no matching' in r.stderr),r.stderr
        print('NATIVE_SDK_OSTREAM_PROBE_PASS')
if __name__=='__main__':
    main()
