# SPDX-License-Identifier: Apache-2.0
"""Actual packaged SDK C++23 source_location context and runtime capture instrumentation."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <source_location>
#ifndef __cpp_lib_source_location
#error actual SDK source_location feature missing
#endif
using Loc=std::source_location;
struct Trace {
    int count=0;
    unsigned lines[4]={};
    char files[4]={};
    constexpr void record(Loc l=Loc::current()){
        if(count<4){lines[count]=l.line();files[count]=l.file_name()[0];}
        ++count;
    }
};
struct Aggregate {Loc source=Loc::current();};
#line 101 "constant.cpp"
constexpr Loc saved=Loc::current();
static_assert(saved.line()==101 && saved.file_name()[0]=='c');
constexpr bool check(){
    Trace t;
#line 200 "alpha.cpp"
    t.record();
#line 300 "beta.cpp"
    t.record();
#line 400 "gamma.cpp"
    Aggregate a{};
    t.record(a.source);
    t.record(saved);
    return t.count==4 && t.lines[0]==200 && t.lines[1]==300 &&
        t.lines[2]==400 && t.lines[3]==101 && t.files[0]=='a' &&
        t.files[1]=='b' && t.files[2]=='g' && t.files[3]=='c' &&
        a.source.column()>0 && a.source.function_name()[0]!='\0';
}
static_assert(check());
"""
BODY="""
extern "C" int exercise(int n){
    Trace t;
#line 510 "delta.cpp"
    if(n>0)t.record();
#line 620 "epsilon.cpp"
    else t.record();
    return check() && t.count==1 && t.lines[0]==(n>0?510:620) &&
        t.files[0]==(n>0?'d':'e') ?0:1;
}
"""

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--compiler',required=True,type=Path)
    p.add_argument('--elf-host-linker',required=True,type=Path)
    p.add_argument('--cxx-include',required=True,type=Path)
    p.add_argument('--target-include',required=True,type=Path)
    p.add_argument('--include',action='append',default=[],type=Path)
    a=p.parse_args()
    if not (a.cxx_include/'source_location').is_file() or not (a.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <source_location> and target c++config.h required')
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-std=c++20','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
             '-I'+str(a.target_include.resolve()),*('-I'+str(x.resolve()) for x in a.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'source_location.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'source_location.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        bad=d/'bad.cpp'
        bad.write_text(PREFIX+'void bad(){auto loc=Loc::current(3); (void)loc;}\n',encoding='ascii')
        r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
        assert r.returncode!=0 and ('no viable' in r.stderr or 'no matching' in r.stderr),r.stderr
        print('NATIVE_SDK_SOURCE_LOCATION_PROBE_PASS')
if __name__=='__main__':
    main()
