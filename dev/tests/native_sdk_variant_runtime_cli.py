# SPDX-License-Identifier: Apache-2.0
"""Actual packaged SDK variant<int,long> guarded get_if and visit."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <variant>
#ifndef __cpp_lib_variant
#error actual variant SDK feature not enabled
#endif
using V=std::variant<int,long>;
struct Visitor {
    constexpr long operator()(int x) const noexcept{return x+1;}
    constexpr long operator()(long x) const noexcept{return x+2;}
};
"""
BODY="""
static_assert(__is_trivially_copyable(V));
static_assert(__is_same(decltype(std::get_if<0>(std::declval<V*>())),int*));
static_assert(__is_same(decltype(std::get_if<long>(std::declval<const V*>())),const long*));
constexpr bool check(){
    V x(3);
    if(x.index()!=0 || !std::holds_alternative<int>(x) ||
       std::get_if<long>(&x)!=nullptr) return false;
    auto p=std::get_if<int>(&x);
    if(!p || *p!=3 || std::visit(Visitor{},x)!=4) return false;
    x.emplace<1>(7L);
    auto q=std::get_if<1>(&x);
    return x.index()==1 && q && *q==7L && std::visit(Visitor{},x)==9L;
}
static_assert(check());
extern "C" int exercise(int i,long l){
    V x(i);
    if(x.index()!=0 || !std::holds_alternative<int>(x) ||
       std::get_if<long>(&x)!=nullptr) return 1;
    auto p=std::get_if<int>(&x);
    if(!p || *p!=i || std::visit(Visitor{},x)!=static_cast<long>(i)+1) return 2;
    x.emplace<1>(l);
    auto q=std::get_if<long>(&x);
    if(x.index()!=1 || !q || *q!=l || std::get_if<int>(&x)!=nullptr) return 3;
    const V& y=x;
    auto r=std::get_if<1>(&y);
    return r && *r==l && std::visit(Visitor{},y)==l+2 ? 0:4;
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
    if not (a.cxx_include/'variant').is_file() or not (a.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <variant> and target c++config.h required')
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-std=c++29','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
             '-I'+str(a.target_include.resolve()),*('-I'+str(x.resolve()) for x in a.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'variant.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'variant.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int,long);\nint main(){return exercise(17,29)||exercise(-5,-13);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        bad=d/'bad.cpp'
        bad.write_text(PREFIX+'void bad(V* p){(void)std::get_if<double>(p);}\n',encoding='ascii')
        r=subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], str(bad)],capture_output=True,text=True,timeout=120)
        assert r.returncode!=0 and 'static assertion failed' in r.stderr,r.stderr
        print('NATIVE_SDK_VARIANT_RUNTIME_PASS')
if __name__=='__main__':
    main()
