# SPDX-License-Identifier: Apache-2.0
"""Actual packaged C++23 SDK byteswap fixed integral widths."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <bit>
#if !defined(__cpp_lib_byteswap) || __cpp_lib_byteswap < 202110L
#error actual byteswap SDK feature not enabled
#endif
enum E : unsigned { value=1 };
template<class T> concept CanSwap=requires(T v){std::byteswap(v);};
"""
BODY="""
static_assert(__is_same(decltype(std::byteswap((unsigned short)0x1234)),unsigned short));
static_assert(__is_same(decltype(std::byteswap(0x12345678u)),unsigned int));
static_assert(__is_same(decltype(std::byteswap(0x123456789abcdef0ULL)),unsigned long long));
static_assert(__is_same(decltype(std::byteswap(-2)),int));
static_assert(std::byteswap((unsigned char)0x81)==0x81);
static_assert(std::byteswap((unsigned short)0x1234)==0x3412);
static_assert(std::byteswap(0x12345678u)==0x78563412u);
static_assert(std::byteswap(0x123456789abcdef0ULL)==0xf0debc9a78563412ULL);
static_assert(std::byteswap(-2)==-16777217);
static_assert(CanSwap<unsigned> && !CanSwap<float> && !CanSwap<E>);
extern "C" int exercise(unsigned int v,unsigned int expected) {
    return std::byteswap(v)==expected && std::byteswap(std::byteswap(v))==v ? 0:1;
}
extern "C" int exercise64(unsigned long long v,unsigned long long expected) {
    return std::byteswap(v)==expected && std::byteswap(std::byteswap(v))==v ? 0:1;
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
    if not (a.cxx_include/'bit').is_file() or not (a.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <bit> and target c++config.h required')
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-std=c++23','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
             '-I'+str(a.target_include.resolve()),*('-I'+str(x.resolve()) for x in a.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'byteswap.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'byteswap.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(unsigned,unsigned); extern "C" int exercise64(unsigned long long,unsigned long long);\nint main(){return exercise(0x80ff0123u,0x2301ff80u)||exercise(0,0)||exercise64(0x01020304050607ffULL,0xff07060504030201ULL);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-lm','-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,op in [('float','std::byteswap(1.0f)'),('enum','std::byteswap(value)')]:
            bad=d/(name+'.cpp')
            bad.write_text(PREFIX+'void bad(){int n=3;(void)'+op+';}\n',encoding='ascii')
            r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and 'no viable function for the call' in r.stderr,(name,r.stderr)
        print('NATIVE_SDK_BYTESWAP_PASS')
if __name__=='__main__':
    main()
