# SPDX-License-Identifier: Apache-2.0
"""Actual packaged SDK filesystem lexical paths only."""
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
struct NotPath {};
template<class T> concept CanPath=requires(T v){P(v);};
"""
BODY="""
static_assert(CanPath<const char*> && !CanPath<NotPath>);
static_assert(__is_same(decltype(P{}.lexically_normal()),P));
extern "C" int exercise(int choice) {
    P p=choice ? P("/alpha/./beta/../gamma.txt") : P("alpha/./beta/../gamma.txt");
    P n=p.lexically_normal();
    if(n!=(choice?P("/alpha/gamma.txt"):P("alpha/gamma.txt"))) return 1;
    if(n.filename()!=P("gamma.txt") || n.stem()!=P("gamma") ||
       n.extension()!=P(".txt")) return 2;
    if(n.parent_path()!=(choice?P("/alpha"):P("alpha"))) return 3;
    if(n.is_absolute()!=bool(choice)) return 4;
    P base=choice?P("/alpha/other"):P("alpha/other");
    if(n.lexically_relative(base)!=P("../gamma.txt")) return 5;
    P composed=base / "leaf" / ".." / "next";
    if(composed.lexically_normal()!=(choice?P("/alpha/other/next"):P("alpha/other/next"))) return 6;
    if(P("a/..").lexically_normal()!=P(".")) return 7;
    if(!P{}.lexically_normal().empty()) return 8;
    // No filesystem access: these are only lexical path strings.
    return 0;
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
        src=d/'filesystem.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'filesystem.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(0)||exercise(1);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-L'+str(a.sdk_lib.resolve()),'-Wl,-rpath,'+str(a.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,op in [('path','P(NotPath{})')]:
            bad=d/(name+'.cpp')
            bad.write_text(PREFIX+'void bad(){int n=3;(void)'+op+';}\n',encoding='ascii')
            r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and ('no viable function for the call' in r.stderr or 'no matching constructor' in r.stderr),(name,r.stderr)
        print('NATIVE_SDK_FILESYSTEM_LEXICAL_PASS')
if __name__=='__main__':
    main()
