# SPDX-License-Identifier: Apache-2.0
"""Actual packaged SDK optional<int> constrained operations and lifetime."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <optional>
#ifndef __cpp_lib_optional
#error actual optional SDK feature not enabled
#endif
using O=std::optional<int>;
struct NoDefault {NoDefault()=delete; explicit NoDefault(int){}};
template<class T> concept CanEmplaceNoArg=requires(T& x){x.emplace();};
"""
BODY="""
static_assert(__is_trivially_copyable(O));
static_assert(CanEmplaceNoArg<O>);
static_assert(!CanEmplaceNoArg<std::optional<NoDefault>>);
constexpr bool check(){
    O x;
    if(x.has_value() || x.value_or(4)!=4) return false;
    x.emplace(7);
    if(!x || *x!=7) return false;
    O y(x);
    x.reset();
    return !x && y.has_value() && *y==7;
}
static_assert(check());
extern "C" int exercise(int n) {
    O a=std::nullopt;
    if(a.has_value() || a.value_or(4)!=4) return 1;
    a.emplace(n);
    if(!a || *a!=n) return 2;
    O b(a);
    a.reset();
    if(a.has_value() || !b.has_value() || *b!=n) return 3;
    a=b;
    if(!a || *a!=n) return 4;
    b=std::nullopt;
    return !b && a.has_value() && *a==n ? 0:5;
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
    if not (a.cxx_include/'optional').is_file() or not (a.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <optional> and target c++config.h required')
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-std=c++29','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
             '-I'+str(a.target_include.resolve()),*('-I'+str(x.resolve()) for x in a.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'optional.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'optional.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        bad=d/'bad.cpp'
        bad.write_text(PREFIX+'void bad(std::optional<NoDefault>& x){x.emplace();}\n',encoding='ascii')
        r=subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], str(bad)],capture_output=True,text=True,timeout=120)
        assert r.returncode!=0 and 'no viable function for the call' in r.stderr,r.stderr
        print('NATIVE_SDK_OPTIONAL_RUNTIME_PASS')
if __name__=='__main__':
    main()
