# SPDX-License-Identifier: Apache-2.0
"""Actual packaged C++23 SDK constexpr multiword bitset operations."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <bitset>
#if !defined(__cpp_lib_constexpr_bitset) || __cpp_lib_constexpr_bitset < 202207L
#error actual constexpr_bitset SDK feature not enabled
#endif
constexpr bool probe(int n){
    std::bitset<130> b;
    b.set(0).set(63).set(64).set(129);
    if(b.count()!=4)return false;
    auto l=b<<1;
    if(l.count()!=3 || !l.test(1) || !l.test(64) || !l.test(65) || l.test(129))return false;
    auto r=b>>1;
    if(r.count()!=3 || !r.test(62) || !r.test(63) || !r.test(128))return false;
    auto mask=~b;
    if(mask.count()!=126 || mask.test(0) || mask.test(129))return false;
    b.flip(65);
    if(!(b|mask).all())return false;
    unsigned pos=64+(n&7);
    b.reset();
    b.set(pos);
    auto s=b>>64;
    return s.count()==1 && s.test(n&7);
}
static_assert(probe(13));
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
    if not (a.cxx_include/'bitset').is_file() or not (a.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <bitset> and target c++config.h required')
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-std=c++23','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
             '-I'+str(a.target_include.resolve()),*('-I'+str(x.resolve()) for x in a.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'constexpr_bitset_multiword.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'constexpr_bitset_multiword.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-L'+str(a.sdk_lib.resolve()),'-Wl,-rpath,'+str(a.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,op in [('out_of_range','static_assert(std::bitset<130>{}.test(130));')]:
            bad=d/(name+'.cpp')
            bad.write_text(PREFIX+op+'\n',encoding='ascii')
            r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and ('constant expression' in r.stderr or 'constant evaluation' in r.stderr or 'a call of a function that is not constexpr' in r.stderr or 'static assertion' in r.stderr),(name,r.stderr)
        print('NATIVE_SDK_CONSTEXPR_BITSET_MULTIWORD_PASS')
if __name__=='__main__':
    main()
