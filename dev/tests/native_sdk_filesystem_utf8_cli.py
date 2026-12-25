# SPDX-License-Identifier: Apache-2.0
"""Actual packaged SDK UTF-8/UTF-32 Unicode scalar lexical path conversion."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <filesystem>
#if !defined(__cpp_lib_filesystem) || __cpp_lib_filesystem < 201703L
#error actual filesystem SDK feature not enabled
#endif
using P=std::filesystem::path;
template<class T> concept CanPath=requires(T v){P(v);};
"""
BODY="""
static_assert(CanPath<const char8_t*> && CanPath<const char32_t*>);
static_assert(!CanPath<const unsigned char*>);
static_assert(__is_same(decltype(P{}.u8string()),std::u8string));
static_assert(__is_same(decltype(P{}.u32string()),std::u32string));
extern "C" int exercise(int include_supplementary) {
    const char32_t scalar[]={U'A',char32_t(0x00e9),char32_t(0x4e2d),
                            include_supplementary?char32_t(0x1f642):char32_t(0x20ac),0};
    const char8_t expected4[]={u8'A',char8_t(0xc3),char8_t(0xa9),
                            char8_t(0xe4),char8_t(0xb8),char8_t(0xad),
                            char8_t(0xf0),char8_t(0x9f),char8_t(0x99),char8_t(0x82),0};
    const char8_t expected3[]={u8'A',char8_t(0xc3),char8_t(0xa9),
                            char8_t(0xe4),char8_t(0xb8),char8_t(0xad),
                            char8_t(0xe2),char8_t(0x82),char8_t(0xac),0};
    const char8_t* expected=include_supplementary?expected4:expected3;
    P from_scalar(scalar);
    P from_utf8(expected);
    if(from_scalar!=from_utf8) return 1;
    auto u8=from_scalar.u8string();
    if(u8.size()!=(include_supplementary?10U:9U)) return 2;
    for(unsigned i=0;i<u8.size();++i) if(u8[i]!=expected[i]) return 3;
    auto u32=from_utf8.u32string();
    if(u32.size()!=4) return 4;
    for(unsigned i=0;i<u32.size();++i) if(u32[i]!=scalar[i]) return 5;
    return P(u8).u32string()==u32 ? 0:6;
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
    if not (a.cxx_include/'filesystem').is_file() or not (a.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <filesystem> and target c++config.h required')
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-std=c++23','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
             '-I'+str(a.target_include.resolve()),*('-I'+str(x.resolve()) for x in a.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'utf8.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'utf8.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(0)||exercise(1);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-L'+str(a.sdk_lib.resolve()),'-Wl,-rpath,'+str(a.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,op in [('unsigned_bytes','P(static_cast<const unsigned char*>(nullptr))')]:
            bad=d/(name+'.cpp')
            bad.write_text(PREFIX+'void bad(){int n=3;(void)'+op+';}\n',encoding='ascii')
            r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and ('no viable function for the call' in r.stderr or 'no matching constructor' in r.stderr),(name,r.stderr)
        print('NATIVE_SDK_FILESYSTEM_UTF8_PASS')
if __name__=='__main__':
    main()
