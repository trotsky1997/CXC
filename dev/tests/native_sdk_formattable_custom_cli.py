# SPDX-License-Identifier: Apache-2.0
"""Actual packaged C++23 SDK formattable custom formatter."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <format>
#include <array>
#if !defined(__cpp_lib_format_ranges) || __cpp_lib_format_ranges < 202207L
#error actual format_ranges SDK feature not enabled
#endif
struct Val{int n;};
struct Bad{};
template<> struct std::formatter<Val,char>:std::formatter<int,char>{
    template<class Context> auto format(const Val& v,Context& ctx)const{
        return std::formatter<int,char>::format(v.n,ctx);
    }
};
static_assert(std::formattable<Val,char>);
static_assert(std::formattable<const Val&,char>);
static_assert(!std::formattable<Bad,char>);
"""
BODY="""
extern "C" int exercise(int n){
    Val v{n};
    if(std::format("{}",v)!=std::format("{}",n))return 1;
    if(std::format("{:04x}",Val{15})!="000f")return 2;
    std::array<Val,2> a={Val{1},Val{2}};
    return std::format("{::02d}",a)=="[01, 02]"?0:3;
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
    if not (a.cxx_include/'format').is_file() or not (a.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <format> and target c++config.h required')
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-std=c++23','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
             '-I'+str(a.target_include.resolve()),*('-I'+str(x.resolve()) for x in a.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'formattable_custom.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'formattable_custom.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(255);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-L'+str(a.sdk_lib.resolve()),'-Wl,-rpath,'+str(a.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,op in [('unformattable','std::format("{}",Bad{})')]:
            bad=d/(name+'.cpp')
            bad.write_text(PREFIX+'void bad(){(void)'+op+';}\n',encoding='ascii')
            r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and ('constant expression' in r.stderr or 'format' in r.stderr or 'constexpr' in r.stderr or 'consteval' in r.stderr),(name,r.stderr)
        print('NATIVE_SDK_FORMATTABLE_CUSTOM_PASS')
if __name__=='__main__':
    main()
