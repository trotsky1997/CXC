# SPDX-License-Identifier: Apache-2.0
"""Actual packaged C++23 SDK spanstream bounded buffer I/O."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <spanstream>
#include <span>
#if !defined(__cpp_lib_spanstream) || __cpp_lib_spanstream < 202106L
#error actual spanstream SDK feature not enabled
#endif
using O=std::ospanstream;
using I=std::ispanstream;
"""
BODY="""
static_assert(__is_constructible(O,std::span<char>));
static_assert(!__is_constructible(O,std::span<const char>));
extern "C" int exercise(int n){
    char storage[32]={};
    O out{std::span<char>(storage)};
    out << "value " << n;
    if(!out || out.span().size()<7 || out.span().data()!=storage) return 1;
    auto written=out.span();
    if(written[0]!='v' || written[5]!=' ') return 2;
    I in{written};
    char name[8]={}; int value=0;
    in.width(8);
    in >> name >> value;
    if(!in || value!=n || name[0]!='v' || name[4]!='e' || name[5]!=0) return 3;
    out.seekp(0);
    out << 'V';
    if(!out || storage[0]!='V') return 4;
    char tiny[1]={};
    O short_out{std::span<char>(tiny)};
    short_out << "AB";
    return short_out.fail() && tiny[0]=='A' ? 0:5;
}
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
    if not (a.cxx_include/'spanstream').is_file() or not (a.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <spanstream> and target c++config.h required')
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-std=c++23','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
             '-I'+str(a.target_include.resolve()),*('-I'+str(x.resolve()) for x in a.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'spanstream.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'spanstream.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-L'+str(a.sdk_lib.resolve()),'-Wl,-rpath,'+str(a.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,op in [('const_buffer','O(std::span<const char>{})')]:
            bad=d/(name+'.cpp')
            bad.write_text(PREFIX+'void bad(){(void)'+op+';}\n',encoding='ascii')
            r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and ('no viable function for the call' in r.stderr or 'conversion' in r.stderr or 'convert' in r.stderr or 'static assertion' in r.stderr),(name,r.stderr)
        print('NATIVE_SDK_SPANSTREAM_PASS')
if __name__=='__main__':
    main()
