# SPDX-License-Identifier: Apache-2.0
"""Actual packaged C++23 SDK file stream roundtrip and position instrumentation."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <fstream>
#include <istream>
#include <ostream>
#include <type_traits>
static_assert(std::is_base_of_v<std::ostream,std::ofstream>);
static_assert(std::is_base_of_v<std::istream,std::ifstream>);
bool probe(const char* path){
    std::ofstream out;
    if(out.is_open())return false;
    out.open(path,std::ios::binary|std::ios::trunc);
    if(!out.is_open() || !out.good() || out.tellp()!=std::streampos(0))return false;
    char bytes[3]={'x',0,'z'};
    out.write(bytes,3);
    if(!out.good() || out.tellp()!=std::streampos(3))return false;
    out.close();
    if(out.is_open() || !out.good())return false;
    out.open(path,std::ios::binary|std::ios::app);
    if(!out.is_open() || !out.good())return false;
    out.put('!');
    if(!out.good() || out.tellp()!=std::streampos(4))return false;
    out.close();
    if(out.is_open() || !out.good())return false;
    std::ifstream in(path,std::ios::binary);
    if(!in.is_open() || !in.good())return false;
    char read[6]={};
    in.read(read,6);
    if(in.gcount()!=4 || !in.eof() || !in.fail() || in.bad() ||
       read[0]!='x' || read[1]!=0 || read[2]!='z' || read[3]!='!')return false;
    in.clear();
    in.seekg(2,std::ios::beg);
    if(!in.good() || in.tellg()!=std::streampos(2) || in.get()!='z' ||
       in.gcount()!=1 || in.tellg()!=std::streampos(3))return false;
    in.close();
    return !in.is_open() && in.good();
}
"""
BODY="""
extern "C" int exercise(const char* p){return probe(p)?0:1;}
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
    if not (a.cxx_include/'fstream').is_file() or not (a.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <fstream> and target c++config.h required')
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-std=c++20','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
             '-I'+str(a.target_include.resolve()),*('-I'+str(x.resolve()) for x in a.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'file_stream.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'file_stream.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(const char*);\nint main(int argc,char** argv){return argc==2?exercise(argv[1]):1;}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-L'+str(a.sdk_lib.resolve()),'-Wl,-rpath,'+str(a.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        payload=d/'owned-cxc-stream.bin'
        subprocess.run([str(exe),str(payload)],check=True,timeout=20)
        assert payload.read_bytes()==bytes([120,0,122,33])
        bad=d/'bad.cpp'
        bad.write_text(PREFIX+"void bad(){std::ofstream a;std::ofstream b(a);}\n",encoding='ascii')
        r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
        assert r.returncode!=0 and ('deleted' in r.stderr or 'no matching' in r.stderr),r.stderr
        print('NATIVE_SDK_FILE_STREAM_PROBE_PASS')
if __name__=='__main__':
    main()
