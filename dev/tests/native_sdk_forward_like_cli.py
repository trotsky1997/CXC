# SPDX-License-Identifier: Apache-2.0
"""Actual packaged C++23 SDK forward_like cv/ref and identity."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <utility>
#include <type_traits>
#if !defined(__cpp_lib_forward_like) || __cpp_lib_forward_like < 202207L
#error actual forward_like SDK feature not enabled
#endif
struct Value {int n;};
static_assert(std::is_same_v<decltype(std::forward_like<int&>(std::declval<Value&>())),Value&>);
static_assert(std::is_same_v<decltype(std::forward_like<const int&>(std::declval<Value&>())),const Value&>);
static_assert(std::is_same_v<decltype(std::forward_like<int>(std::declval<Value&>())),Value&&>);
static_assert(std::is_same_v<decltype(std::forward_like<const int>(std::declval<Value&>())),const Value&&>);
static_assert(std::is_same_v<decltype(std::forward_like<volatile int&>(std::declval<Value&>())),Value&>);
static_assert(std::is_same_v<decltype(std::forward_like<int&>(std::declval<const Value&>())),const Value&>);
constexpr int classify(Value& v){return v.n+1;}
constexpr int classify(const Value& v){return v.n+2;}
constexpr int classify(Value&& v){return v.n+3;}
constexpr int classify(const Value&& v){return v.n+4;}
constexpr bool probe(int n){
    Value v{n};
    std::forward_like<int&>(v).n=n+5;
    return classify(std::forward_like<int&>(v))==n+6
        && classify(std::forward_like<const int&>(v))==n+7
        && classify(std::forward_like<int>(v))==n+8
        && classify(std::forward_like<const int>(v))==n+9
        && &std::forward_like<int&>(v)==&v;
}
static_assert(probe(13));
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
    if not (a.cxx_include/'utility').is_file() or not (a.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <utility> and target c++config.h required')
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-std=c++23','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
             '-I'+str(a.target_include.resolve()),*('-I'+str(x.resolve()) for x in a.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'forward_like.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'forward_like.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-L'+str(a.sdk_lib.resolve()),'-Wl,-rpath,'+str(a.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,op in [('const_write','(std::forward_like<const int&>(v).n=2)')]:
            bad=d/(name+'.cpp')
            bad.write_text(PREFIX+'void bad(){Value v{1};(void)'+op+';}\n',encoding='ascii')
            r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and ('const' in r.stderr or 'modifiable' in r.stderr or 'read-only' in r.stderr),(name,r.stderr)
        print('NATIVE_SDK_FORWARD_LIKE_PASS')
if __name__=='__main__':
    main()
