# SPDX-License-Identifier: Apache-2.0
"""Actual packaged C++23 SDK move_only_function state and ownership."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <functional>
#if !defined(__cpp_lib_move_only_function) || __cpp_lib_move_only_function < 202110L
#error actual move_only_function SDK feature not enabled
#endif
using F=std::move_only_function<int(int)>;
struct Counter {
    int n;
    explicit Counter(int x):n(x){}
    Counter(const Counter&)=delete;
    Counter(Counter&&)=default;
    int operator()(int delta){n+=delta;return n;}
};
struct Bad { void operator()(){} };
template<class T> concept CanWrap=requires(T v){F(static_cast<T&&>(v));};
"""
BODY="""
static_assert(__is_constructible(F,F&&));
static_assert(!__is_constructible(F,const F&));
static_assert(CanWrap<Counter> && !CanWrap<Bad>);
extern "C" int exercise(int n) {
    F f=Counter(n);
    if(!f || f(2)!=n+2) return 1;
    F g(static_cast<F&&>(f));
    if(!g || g(3)!=n+5) return 2;
    F h=[](int x){return x+10;};
    g.swap(h);
    if(!g || !h || g(n)!=n+10 || h(4)!=n+9) return 3;
    h=nullptr;
    if(h) return 4;
    g=Counter(n);
    return g && g(1)==n+1 ? 0:5;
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
    if not (a.cxx_include/'functional').is_file() or not (a.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <functional> and target c++config.h required')
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-std=c++23','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
             '-I'+str(a.target_include.resolve()),*('-I'+str(x.resolve()) for x in a.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'move_only_function.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'move_only_function.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-L'+str(a.sdk_lib.resolve()),'-Wl,-rpath,'+str(a.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,op in [('bad_callable','F(Bad{})')]:
            bad=d/(name+'.cpp')
            bad.write_text(PREFIX+'void bad(){int n=3;(void)'+op+';}\n',encoding='ascii')
            r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and ('no viable function for the call' in r.stderr or 'no matching constructor' in r.stderr),(name,r.stderr)
        print('NATIVE_SDK_MOVE_ONLY_FUNCTION_PASS')
if __name__=='__main__':
    main()
