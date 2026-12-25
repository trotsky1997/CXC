# SPDX-License-Identifier: Apache-2.0
"""Actual packaged C++23 SDK basic_iostream move assignment stream state and buffer instrumentation."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <iostream>
#include <utility>
#include <type_traits>
struct Buffer:std::streambuf{
    char first;
    int reads=0,writes=0;
    char written=0;
    explicit Buffer(char c):first(c){}
    int_type underflow()override{
        return reads<2?traits_type::to_int_type(char(first+reads)):traits_type::eof();
    }
    int_type uflow()override{
        auto c=underflow();
        if(!traits_type::eq_int_type(c,traits_type::eof()))++reads;
        return c;
    }
    int_type overflow(int_type c)override{
        if(traits_type::eq_int_type(c,traits_type::eof()))return c;
        ++writes;written=traits_type::to_char_type(c);return c;
    }
};
struct Stream:std::basic_iostream<char>{
    explicit Stream(Buffer* b):std::basic_iostream<char>(b){}
    Stream& operator=(Stream&& x){
        std::basic_iostream<char>::operator=(std::move(x));
        return *this;
    }
};
static_assert(std::is_move_assignable_v<Stream>);
static_assert(!std::is_copy_assignable_v<Stream>);
bool probe(int n){
    char a=n>0?'a':'d';
    Buffer inA(a),inB('x');
    Stream x(&inA),y(&inB);
    x.fill('#');y.fill('!');
    if(x.get()!=a || x.gcount()!=1 || y.gcount()!=0 || inA.reads!=1 || inB.reads!=0)return false;
    Stream& ret=(y=std::move(x));
    if(&ret!=&y || x.rdbuf()!=&inA || y.rdbuf()!=&inB ||
       x.fill()!='!' || y.fill()!='#' || x.gcount()!=0 || y.gcount()!=1 ||
       inA.reads!=1 || inB.reads!=0 || inA.writes!=0 || inB.writes!=0)return false;
    if(x.get()!=a+1 || y.get()!='x' || inA.reads!=2 || inB.reads!=1)return false;
    x.put('p');y.put('q');
    return x.good() && y.good() && inA.writes==1 && inA.written=='p' &&
        inB.writes==1 && inB.written=='q';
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
    if not (a.cxx_include/'iostream').is_file() or not (a.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <iostream> and target c++config.h required')
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-std=c++20','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
             '-I'+str(a.target_include.resolve()),*('-I'+str(x.resolve()) for x in a.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'iostream_move.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'iostream_move.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-L'+str(a.sdk_lib.resolve()),'-Wl,-rpath,'+str(a.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        bad=d/'bad.cpp'
        bad.write_text(PREFIX+"void bad(){Buffer b('a');Stream x(&b),y(&b);y=x;}\n",encoding='ascii')
        r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
        assert r.returncode!=0 and ('deleted' in r.stderr or 'no viable' in r.stderr),r.stderr
        print('NATIVE_SDK_IOSTREAM_MOVE_PROBE_PASS')
if __name__=='__main__':
    main()
