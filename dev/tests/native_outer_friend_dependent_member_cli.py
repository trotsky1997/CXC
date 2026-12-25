# SPDX-License-Identifier: Apache-2.0
"""C++20 outer-dependent friend constraints through dependent member type qualifiers."""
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
struct S {using type=int;};
template<class T> struct Box{using type=T;};
template<class U> int g(typename U::type t) requires(sizeof(t)>0);
template<class T> struct D{
    using Fixed=typename Box<int>::type;
    template<class U> friend void fixed(D,U) requires(sizeof(Fixed)>0);
    template<class U> friend int g(typename U::type t) requires(sizeof(t)>0);
};
template<class U> int g(typename U::type t) requires(sizeof(t)>0){return int(t);}
template<class T> struct E {
    using Alias=typename T::type;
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
            'alias':'template<class T> struct D{using Alias=typename T::type;template<class U> friend void f(D,U) requires(sizeof(Alias)>0);};'
                    'static_assert(sizeof(D<S>)>0);',
            'parameter':'template<class T> struct D{template<class U> friend void f(typename T::type t,U) requires(sizeof(t)>0);};'
                        'static_assert(sizeof(D<S>)>0);',
            'classqual':'template<class T> struct D{using Alias=typename Box<T>::type;template<class U> friend void f(D,U) requires(sizeof(Alias)>0);};'
                        'static_assert(sizeof(D<int>)>0);',
            'nested':'template<class T> struct D{using Alias=typename T::nested::type;template<class U> friend void f(D,U) requires(sizeof(Alias)>0);};'
                     'static_assert(sizeof(D<S>)>0);',
        }
        diagnostic='a friend function template constrained by an enclosing parameter must be a definition'
        for name,source in bad.items():
            f=d/(name+'.cpp')
            f.write_text('struct S{using type=int;struct nested{using type=int;};};template<class T> struct Box{using type=T;};\n'
                         +source,encoding='ascii')
            r=subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], str(f)],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and diagnostic in r.stderr,(name,r.stderr)

if __name__=='__main__':
    main()
