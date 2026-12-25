# SPDX-License-Identifier: Apache-2.0
"""C++20 friend constraints depending on direct outer names in expression placeholders."""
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
struct S{static int make();};
template<int N> struct Box{int a[N];};
template<class U> int g(decltype(U::make()) t) requires(sizeof(t)>0);
template<class T> struct D{
    using Fixed=decltype(S::make());
    template<class U> friend int g(decltype(U::make()) t) requires(sizeof(t)>0);
    template<int N> friend void own(Box<N+1> t) requires(sizeof(t)>0);
    template<class U> friend void fixed(D,U) requires(sizeof(Fixed)>0);
};
template<class U> int g(decltype(U::make()) t) requires(sizeof(t)>0){return int(t);}
template<class T> struct E{
    using Alias=decltype(T::make());
    template<class U> friend int h(E,U) requires(sizeof(Alias)>0){return 4;}
};
static_assert(sizeof(D<S>)>0);
extern "C" int exercise(){return g<S>(3)+h(E<S>{},1);}
""",encoding='ascii')
        obj=d/'good.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        host=d/'host.cpp'
        host.write_text('extern "C" int exercise();\nint main(){return exercise()==7?0:1;}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(host),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        bad={
            'decltype_alias':'template<class T> struct D{using Alias=decltype(T::make());template<class U> friend void f(D,U) requires(sizeof(Alias)>0);};'
                             'static_assert(sizeof(D<S>)>0);',
            'decltype_parameter':'template<class T> struct D{template<class U> friend void f(decltype(T::make()) t,U) requires(sizeof(t)>0);};'
                                 'static_assert(sizeof(D<S>)>0);',
            'value_alias':'template<int N> struct D{using Alias=Box<N+1>;template<class U> friend void f(D,U) requires(sizeof(Alias)>0);};'
                          'static_assert(sizeof(D<1>)>0);',
            'value_parameter':'template<int N> struct D{template<class U> friend void f(Box<N+1> t,U) requires(sizeof(t)>0);};'
                              'static_assert(sizeof(D<1>)>0);',
        }
        diagnostic='a friend function template constrained by an enclosing parameter must be a definition'
        for name,source in bad.items():
            f=d/(name+'.cpp')
            f.write_text('struct S{static int make();};template<int N> struct Box{int a[N];};\n'+source,encoding='ascii')
            r=subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], str(f)],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and diagnostic in r.stderr,(name,r.stderr)

if __name__=='__main__':
    main()
