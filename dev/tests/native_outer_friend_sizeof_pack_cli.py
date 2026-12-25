# SPDX-License-Identifier: Apache-2.0
"""C++20 outer dependency of sizeof... in friend template constraints."""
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
template<class... Us> int f(Us... xs) requires(sizeof...(Us)>0);
template<class... Ts> struct D {
    template<class... Us> friend int f(Us... xs) requires(sizeof...(Us)>0);
    template<class... Us> requires(sizeof...(Us)>0) friend void own(D,Us...);
    template<class... Us> friend void local(D,Us... xs) requires requires(Us... ys) {
        requires sizeof...(ys)>0;
    };
};
template<class... Us> int f(Us... xs) requires(sizeof...(Us)>0){return sizeof...(Us);}
template<class... Ts> struct E {
    template<class U> friend int outer(E,U) requires(sizeof...(Ts)>0) {return sizeof...(Ts);}
};
static_assert(sizeof(D<int>)>0);
extern "C" int exercise(){return f(1,2)+outer(E<int,long>{},1);}
""",encoding='ascii')
        obj=d/'good.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        host=d/'host.cpp'
        host.write_text('extern "C" int exercise();\nint main(){return exercise()==4?0:1;}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(host),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        bad={
            'type_pack':'template<class...Ts> struct D{template<class U> friend void f(D,U) requires(sizeof...(Ts)>0);};'
                        'static_assert(sizeof(D<int>)>0);',
            'empty_pack':'template<class...Ts> struct D{template<class U> friend void f(D,U) requires(sizeof...(Ts)>0);};'
                         'static_assert(sizeof(D<>)>0);',
            'value_pack':'template<int...Ns> struct D{template<class...Us> requires(sizeof...(Ns)>0) friend void f(D,Us...);};'
                         'static_assert(sizeof(D<1>)>0);',
            'nested':'template<class...Ts> struct D{template<class U> friend void f(D,U) requires requires{'
                     'requires sizeof...(Ts)>0;};};static_assert(sizeof(D<int>)>0);',
        }
        diagnostic='a friend function template constrained by an enclosing parameter must be a definition'
        for name,source in bad.items():
            f=d/(name+'.cpp')
            f.write_text(source,encoding='ascii')
            r=subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], str(f)],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and diagnostic in r.stderr,(name,r.stderr)

if __name__=='__main__':
    main()
