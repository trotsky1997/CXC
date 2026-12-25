# SPDX-License-Identifier: Apache-2.0
"""Actual packaged C++23 SDK to_underlying exact enum types."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <utility>
#if !defined(__cpp_lib_to_underlying) || __cpp_lib_to_underlying < 202102L
#error actual to_underlying SDK feature not enabled
#endif
enum class Signed : signed char { neg=-7, pos=3 };
enum class Wide : unsigned long long { high=0x8000000000000000ULL };
enum Plain : unsigned short { plain=1234 };
template<class T> concept CanUnderlying=requires(T v){std::to_underlying(v);};
"""
BODY="""
static_assert(__is_same(decltype(std::to_underlying(Signed::neg)),signed char));
static_assert(__is_same(decltype(std::to_underlying(Wide::high)),unsigned long long));
static_assert(__is_same(decltype(std::to_underlying(plain)),unsigned short));
static_assert(std::to_underlying(Signed::neg)==-7);
static_assert(std::to_underlying(Wide::high)==0x8000000000000000ULL);
static_assert(std::to_underlying(plain)==1234);
static_assert(noexcept(std::to_underlying(Signed::pos)));
static_assert(CanUnderlying<Signed> && CanUnderlying<Wide> && CanUnderlying<Plain>);
static_assert(!CanUnderlying<int> && !CanUnderlying<double>);
extern "C" int exercise(int v) {
    Signed x=static_cast<Signed>(v);
    return std::to_underlying(x)==v ? 0:1;
}
extern "C" int exercise64(unsigned long long v) {
    Wide x=static_cast<Wide>(v);
    return std::to_underlying(x)==v ? 0:1;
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
    if not (a.cxx_include/'utility').is_file() or not (a.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <utility> and target c++config.h required')
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-std=c++23','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
             '-I'+str(a.target_include.resolve()),*('-I'+str(x.resolve()) for x in a.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'to_underlying.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'to_underlying.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int); extern "C" int exercise64(unsigned long long);\nint main(){return exercise(-127)||exercise(127)||exercise(0)||exercise64(0x8000000000000000ULL)||exercise64(0xffffffffffffffffULL);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-lm','-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,op in [('float','std::to_underlying(1.0f)'),('int','std::to_underlying(1)')]:
            bad=d/(name+'.cpp')
            bad.write_text(PREFIX+'void bad(){int n=3;(void)'+op+';}\n',encoding='ascii')
            r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and 'no viable function for the call' in r.stderr,(name,r.stderr)
        print('NATIVE_SDK_TO_UNDERLYING_PASS')
if __name__=='__main__':
    main()
