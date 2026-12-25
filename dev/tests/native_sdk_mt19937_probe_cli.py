# SPDX-License-Identifier: Apache-2.0
"""Actual packaged C++23 SDK mt19937 state boundary instrumentation."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <random>
using Engine=std::mt19937;
static_assert(std::uniform_random_bit_generator<Engine>);
static_assert(Engine::word_size==32 && Engine::state_size==624 && Engine::shift_size==397);
static_assert(Engine::min()==0 && Engine::max()==4294967295ULL);
struct Probe{
    Engine engine;
    int generated=0;
    Engine::result_type next(){++generated;return engine();}
};
bool probe(int n){
    Probe consumed;
    Engine skipped;
    int targets[4]={623,624,625,9999};
    int prior=0;
    for(int i=0;i<4;++i){
        while(consumed.generated<targets[i])(void)consumed.next();
        skipped.discard(targets[i]-prior);
        prior=targets[i];
        if(!(consumed.engine==skipped))return false;
    }
    if(consumed.next()!=4123659995ULL || skipped()!=4123659995ULL ||
       consumed.generated!=10000 || !(consumed.engine==skipped))return false;
    Engine a(static_cast<Engine::result_type>(n)), b=a;
    for(int i=0;i<630;++i)if(a()!=b())return false;
    if(!(a==b))return false;
    a.seed();Engine fresh;
    return a==fresh && a()==fresh();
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
    if not (a.cxx_include/'random').is_file() or not (a.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <random> and target c++config.h required')
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-std=c++20','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
             '-I'+str(a.target_include.resolve()),*('-I'+str(x.resolve()) for x in a.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'mt19937.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'mt19937.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-L'+str(a.sdk_lib.resolve()),'-Wl,-rpath,'+str(a.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        bad=d/'bad.cpp'
        bad.write_text(PREFIX+"using Bad=std::mersenne_twister_engine<unsigned,32,624,625,31,0x9908b0df,11,0xffffffff,7,0x9d2c5680,15,0xefc60000,18,1812433253>;Bad b;\n",encoding='ascii')
        r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
        assert r.returncode!=0 and 'static assertion' in r.stderr,r.stderr
        print('NATIVE_SDK_MT19937_PROBE_PASS')
if __name__=='__main__':
    main()
