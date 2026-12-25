# SPDX-License-Identifier: Apache-2.0
"""Scope of owner specifier phase in out-of-class nested class definitions."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

BODY="""
template<typename T> struct Outer {
    using Element=T;
    template<bool B> using Base=T;
    template<bool B> class Iterator;
};
template<typename T>
template<bool B>
class Outer<T>::Iterator {
    using Type = Outer::Base<B>;
    using Plain = Outer::Element;
    using Explicit = typename Outer::template Base<B>;
public:
    static constexpr Type f(Plain x){return static_cast<Explicit>(x);}
};
struct A {using type=int;};
template<class T> using Alias=T::type;
static_assert(__is_same(Alias<A>,int));
static_assert(Outer<int>::Iterator<true>::f(3)==3);
static_assert(Outer<long>::Iterator<false>::f(4L)==4L);
extern "C" int exercise(int n){
    return Outer<int>::Iterator<true>::f(n)==n &&
        Outer<long>::Iterator<false>::f(n)==n ? 0:1;
}
"""

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--compiler',required=True,type=Path)
    p.add_argument('--elf-host-linker',required=True,type=Path)
    a=p.parse_args()
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux']
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'nested.cpp'
        src.write_text(BODY,encoding='ascii')
        for standard in ('c++20','c++23'):
            obj=d/(standard+'.o')
            r=subprocess.run(profile+['-std='+standard,'-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
            assert r.returncode==0,r.stderr
            h=d/'host.cpp'
            h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
            exe=d/standard
            subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
            subprocess.run([str(exe)],check=True,timeout=20)
        for standard,name,source,diag in [
            ('c++17','outside','template<class T>struct X{using type=int;static type f();}; template<class T>X<T>::type X<T>::f(){return 3;}','before the declarator-id needs typename'),
            ('c++23','block','template<class T>void bad(){T::type value;}','needs typename to name a type'),
            ('c++23','value','template<class T>struct X{static constexpr int value=3;template<bool B>class Y;};template<class T>template<bool B>class X<T>::Y{using Type=X::value;};X<int>::Y<true> y;','syntax error')]:
            bad=d/(name+'.cpp')
            bad.write_text(source+'\n',encoding='ascii')
            r=subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], '-std='+standard, str(bad)],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and diag in r.stderr,(name,r.stderr)
        print('NESTED_CLASS_OWNER_TYPENAME_PASS')
if __name__=='__main__':
    main()
