# SPDX-License-Identifier: Apache-2.0
"""Actual packaged SDK C++23 optional monadic transform/and_then/or_else."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <optional>
#if !defined(__cpp_lib_optional) || __cpp_lib_optional < 202110L
#error actual monadic optional SDK feature not enabled
#endif
using O=std::optional<int>;
"""
BODY="""
constexpr bool check(int n){
    O x(n), none;
    int maps=0, chains=0, fallbacks=0;
    auto map=[&](int v){++maps; return long(v)+2;};
    auto chain=[&](long v)->std::optional<long>{
        ++chains;
        return v>0 ? std::optional<long>(v*2):std::nullopt;
    };
    auto fallback=[&]()->std::optional<long>{++fallbacks;return 31L;};
    auto engaged=x.transform(map).and_then(chain).or_else(fallback);
    auto missing=none.transform(map).and_then(chain).or_else(fallback);
    if(maps!=1 || chains!=1 || !engaged || !missing || *missing!=31L) return false;
    if(n+2>0){
        if(fallbacks!=1 || *engaged!=2L*(n+2)) return false;
    }else{
        if(fallbacks!=2 || *engaged!=31L) return false;
    }
    const O y(n);
    auto z=y.transform([](const int& v){return long(v)+5;});
    static_assert(__is_same(decltype(z),std::optional<long>));
    return z && *z==long(n)+5;
}
static_assert(check(3) && check(-5));
extern "C" int exercise(int n){return check(n)?0:1;}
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
             '-std=c++23','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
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
        bad.write_text(PREFIX+'void bad(O& x){(void)x.and_then([](int n){return n;});}\n',encoding='ascii')
        r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
        assert r.returncode!=0 and ('static assertion' in r.stderr or 'no viable function for the call' in r.stderr),r.stderr
        print('NATIVE_SDK_OPTIONAL_MONADIC_PASS')
if __name__=='__main__':
    main()
