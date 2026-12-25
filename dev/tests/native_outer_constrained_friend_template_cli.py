# SPDX-License-Identifier: Apache-2.0
"""C++20 outer-dependent constrained friend function template declarations."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--compiler',required=True,type=Path)
    p.add_argument('--elf-host-linker',required=True,type=Path)
    a=p.parse_args()
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux','-std=c++20']
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'good.cpp'
        src.write_text("""
template<class A,class B> concept Same=__is_same(A,B);
template<class U> requires(sizeof(U)>0) int g(U);
template<class U> int h(U) requires(sizeof(U)>0);
template<Same<int> U> int k(U);
template<class T> struct D {
    template<class U> requires(sizeof(U)>0) friend int g(U);
    template<class U> friend int h(U) requires(sizeof(U)>0);
    template<Same<int> U> friend int k(U);
    template<class U> friend void signature(D,T,U) requires(sizeof(U)>0);
};
template<class U> requires(sizeof(U)>0) int g(U){return 1;}
template<class U> int h(U) requires(sizeof(U)>0){return 2;}
template<Same<int> U> int k(U){return 3;}
template<class T> struct E {
    template<class U> friend int outer(E,U) requires(sizeof(T)>0){return 4;}
};
static_assert(sizeof(D<int>)>0);
extern "C" int run(){return g(1)+h(1)+k(1)+outer(E<int>{},1);}
""",encoding='ascii')
        obj=d/'good.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        host=d/'host.cpp'
        host.write_text('extern "C" int run();\nint main(){return run()==10?0:1;}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(host),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        bad={
            'trailing':'template<class T> struct D{template<class U> friend void f(D,U) requires(sizeof(T)>0);};'
                       'static_assert(sizeof(D<int>)>0);',
            'head':'template<class T> struct D{template<class U> requires(sizeof(T)>0) friend void f(D,U);};'
                   'static_assert(sizeof(D<int>)>0);',
            'type_constraint':'template<class A,class B> concept Same=__is_same(A,B);'
                              'template<class T> struct D{template<Same<T> U> friend void f(D,U);};'
                              'static_assert(sizeof(D<int>)>0);',
            'outer_value':'template<bool B> struct D{template<class U> friend void f(D,U) requires B;};'
                          'static_assert(sizeof(D<false>)>0);',
        }
        diagnostic='a friend function template constrained by an enclosing parameter must be a definition'
        for name,source in bad.items():
            f=d/(name+'.cpp')
            f.write_text(source,encoding='ascii')
            r=subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], str(f)],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and diagnostic in r.stderr,(name,r.stderr)

if __name__=='__main__':
    main()
