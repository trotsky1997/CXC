# SPDX-License-Identifier: Apache-2.0
"""Actual packaged C++23 SDK random-engine block discard and public state instrumentation."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <random>
#include <type_traits>
using Base=std::minstd_rand;
using Engine=std::discard_block_engine<Base,5,2>;
static_assert(std::uniform_random_bit_generator<Base>);
static_assert(std::uniform_random_bit_generator<Engine>);
static_assert(Engine::block_size==5 && Engine::used_block==2);
static_assert(Engine::min()==1 && Engine::max()==2147483646);
bool probe(unsigned long seed){
    Base plain(seed);
    Engine e(seed);
    Base::result_type expected=seed%2147483647;
    if(expected==0)expected=1;
    int steps=0;
    int positions[5]={1,2,6,7,11};
    for(int i=0;i<5;++i){
        while(steps<positions[i]){
            expected=(expected*48271ULL)%2147483647ULL;
            if(plain()!=expected)return false;
            ++steps;
        }
        if(e()!=expected || !(e.base()==plain))return false;
    }
    // The next two exposed results are positions 12 and 16.
    Engine copied=e;
    e.discard(2);
    while(steps<16){
        expected=(expected*48271ULL)%2147483647ULL;
        if(plain()!=expected)return false;
        ++steps;
    }
    (void)copied(); (void)copied();
    if(!(e==copied) || !(e.base()==plain))return false;
    // Seed resets the block boundary; explicit reseed must reproduce the sequence.
    e.seed(seed);
    Base again(seed);
    return e()==again() && e.base()==again;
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
             '-std=c++23','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
             '-I'+str(a.target_include.resolve()),*('-I'+str(x.resolve()) for x in a.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'random.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'random.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(1)||exercise(0);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-L'+str(a.sdk_lib.resolve()),'-Wl,-rpath,'+str(a.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        bad=d/'bad.cpp'
        bad.write_text(PREFIX+'std::discard_block_engine<Base,2,3> invalid;\n',encoding='ascii')
        r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
        assert r.returncode!=0 and 'static assertion' in r.stderr,r.stderr
        print('NATIVE_SDK_RANDOM_ENGINE_PROBE_PASS')
if __name__=='__main__':
    main()
