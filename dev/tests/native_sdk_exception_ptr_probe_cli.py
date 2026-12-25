# SPDX-License-Identifier: Apache-2.0
"""Actual packaged C++23 SDK exception_ptr propagation and lifetime instrumentation."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <exception>
#include <type_traits>
struct Trace{int live=0;int created=0;int destroyed=0;int caught=0;};
struct Error:std::exception{
    Trace* t;
    int n;
    Error(Trace* tt,int nn)noexcept:t(tt),n(nn){++t->live;++t->created;}
    Error(const Error& x)noexcept:std::exception(x),t(x.t),n(x.n){++t->live;++t->created;}
    ~Error()noexcept override{--t->live;++t->destroyed;}
    const char* what()const noexcept override{return "tracked";}
};
static_assert(std::is_copy_constructible_v<std::exception>);
static_assert(std::is_copy_constructible_v<std::exception_ptr>);
bool probe(int n){
    Trace t;
    if(std::current_exception())return false;
    {
        std::exception_ptr held=std::make_exception_ptr(Error(&t,n));
        if(!held || t.live<1 || t.live!=t.created-t.destroyed)return false;
        std::exception_ptr also=held;
        held=std::exception_ptr{};
        if(held || !also || t.live<1)return false;
        try{
            std::rethrow_exception(also);
        }catch(const Error& e){
            ++t.caught;
            if(e.n!=n || e.what()[0]!='t' || !std::current_exception() || t.live<1)return false;
        }catch(...){return false;}
        try{
            std::rethrow_exception(also);
        }catch(const std::exception& e){
            ++t.caught;
            if(e.what()[0]!='t' || t.live<1)return false;
        }catch(...){return false;}
        if(t.caught!=2 || std::current_exception() || t.live<1)return false;
    }
    return t.live==0 && t.created==t.destroyed && t.created>=2;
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
    if not (a.cxx_include/'exception').is_file() or not (a.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <exception> and target c++config.h required')
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-std=c++20','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
             '-I'+str(a.target_include.resolve()),*('-I'+str(x.resolve()) for x in a.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'exception.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'exception.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-L'+str(a.sdk_lib.resolve()),'-Wl,-rpath,'+str(a.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        bad=d/'bad.cpp'
        bad.write_text(PREFIX+"void bad(){std::rethrow_exception(7);}\n",encoding='ascii')
        r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
        assert r.returncode!=0 and ('no viable' in r.stderr or 'no matching' in r.stderr or 'convert' in r.stderr),r.stderr
        print('NATIVE_SDK_EXCEPTION_PTR_PROBE_PASS')
if __name__=='__main__':
    main()
