# SPDX-License-Identifier: Apache-2.0
"""C++20 outer friend constraints via dependent class-template type arguments."""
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
template<class T> struct Box {T value;};
template<class... Ts> struct PackBox {};
template<class U> int g(Box<U> b) requires(sizeof(b)>0);
template<class T> struct D {
    using Fixed=Box<int>;
    template<class U> friend void fixed(D,U) requires(sizeof(Fixed)>0);
    template<class U> friend int g(Box<U> b) requires(sizeof(b)>0);
    template<class... Us> friend void own_pack(D,PackBox<Us...> b) requires(sizeof(b)>0);
};
template<class U> int g(Box<U> b) requires(sizeof(b)>0){return int(b.value);}
template<class T> struct E {
    using Alias=Box<T>;
    template<class U> friend int h(E,U) requires(sizeof(Alias)>0){return 4;}
};
static_assert(sizeof(D<int>)>0);
extern "C" int exercise(){return g(Box<int>{3})+h(E<int>{},1);}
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
            'alias':'template<class T> struct D{using Alias=Box<T>;template<class U> friend void f(D,U) requires(sizeof(Alias)>0);};'
                    'static_assert(sizeof(D<int>)>0);',
            'parameter':'template<class T> struct D{template<class U> friend void f(Box<T> b,U) requires(sizeof(b)>0);};'
                        'static_assert(sizeof(D<int>)>0);',
            'nested':'template<class T> struct D{using Alias=Box<Box<T>>*;template<class U> friend void f(D,U) requires(sizeof(Alias)>0);};'
                     'static_assert(sizeof(D<int>)>0);',
            'pack':'template<class...Ts> struct D{using Alias=PackBox<Ts...>;template<class U> friend void f(D,U) requires(sizeof(Alias)>0);};'
                   'static_assert(sizeof(D<int,long>)>0);'
        }
        diagnostic='a friend function template constrained by an enclosing parameter must be a definition'
        for name,source in bad.items():
            f=d/(name+'.cpp')
            f.write_text('template<class T> struct Box {T value;}; template<class...Ts> struct PackBox {};\n'+source,encoding='ascii')
            r=subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], str(f)],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and diagnostic in r.stderr,(name,r.stderr)

if __name__=='__main__':
    main()
