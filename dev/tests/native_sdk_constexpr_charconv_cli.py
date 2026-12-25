# SPDX-License-Identifier: Apache-2.0
"""Actual packaged C++23 SDK constexpr integer charconv."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <charconv>
#if !defined(__cpp_lib_constexpr_charconv) || __cpp_lib_constexpr_charconv < 202207L
#error actual constexpr charconv SDK feature not enabled
#endif
constexpr bool probe(int n){
    char b[8]={};
    auto t=std::to_chars(b,b+8,n);
    if(t.ec!=std::errc{} || t.ptr!=b+3 || b[0]!='-' || b[1]!='1' || b[2]!=char('0'+(-n-10)))return false;
    int v=0;
    auto r=std::from_chars(b,t.ptr,v);
    if(r.ec!=std::errc{} || r.ptr!=t.ptr || v!=n)return false;
    char h[4]={};
    auto x=std::to_chars(h,h+4,42,16);
    if(x.ec!=std::errc{} || x.ptr!=h+2 || h[0]!='2' || h[1]!='a')return false;
    v=0;
    auto y=std::from_chars(h,x.ptr,v,16);
    if(y.ec!=std::errc{} || y.ptr!=x.ptr || v!=42)return false;
    char z[1]={};
    auto small=std::to_chars(z,z+1,42);
    if(small.ec!=std::errc::value_too_large || small.ptr!=z+1)return false;
    const char bad[]="q";
    v=7;
    auto invalid=std::from_chars(bad,bad+1,v);
    return invalid.ec==std::errc::invalid_argument && invalid.ptr==bad && v==7;
}
static_assert(probe(-13));
"""
BODY="""
extern "C" int exercise(int n){return probe(-10-(n&7))?0:1;}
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
    if not (a.cxx_include/'charconv').is_file() or not (a.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <charconv> and target c++config.h required')
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-std=c++23','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
             '-I'+str(a.target_include.resolve()),*('-I'+str(x.resolve()) for x in a.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'constexpr_charconv.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'constexpr_charconv.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-L'+str(a.sdk_lib.resolve()),'-Wl,-rpath,'+str(a.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,op in [('bool_value','void bad(){char b[2];std::to_chars(b,b+2,true);}')]:
            bad=d/(name+'.cpp')
            bad.write_text(PREFIX+op+'\n',encoding='ascii')
            r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and ('deleted' in r.stderr or 'no viable' in r.stderr),(name,r.stderr)
        print('NATIVE_SDK_CONSTEXPR_CHARCONV_PASS')
if __name__=='__main__':
    main()
