# SPDX-License-Identifier: Apache-2.0
"""C++20 outer friend constraints via direct dependency of a constexpr class member."""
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
template<class T> struct D {
    static constexpr bool enabled=true;
    template<class U> friend void fixed(D,U) requires enabled;
    template<class U> friend void own(D,U) requires(sizeof(U)>0);
};
template<class T> struct E{
    static constexpr bool enabled=sizeof(T)>0;
    template<class U> friend int h(E,U) requires enabled {return 4;}
};
static_assert(sizeof(D<int>)>0);
extern "C" int exercise(){return h(E<int>{},1);}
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
            'type_initializer':'template<class T> struct D{static constexpr bool enabled=sizeof(T)>0;'
                               'template<class U> friend void f(D,U) requires enabled;};static_assert(sizeof(D<int>)>0);',
            'value_initializer':'template<bool B> struct D{static constexpr bool enabled=B;'
                                'template<class U> friend void f(D,U) requires enabled;};static_assert(sizeof(D<false>)>0);',
            'braced_initializer':'template<class T> struct D{static constexpr bool enabled{sizeof(T)>0};'
                                 'template<class U> friend void f(D,U) requires enabled;};static_assert(sizeof(D<int>)>0);',
        }
        diagnostic='a friend function template constrained by an enclosing parameter must be a definition'
        for name,source in bad.items():
            f=d/(name+'.cpp')
            f.write_text(source,encoding='ascii')
            r=subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], str(f)],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and diagnostic in r.stderr,(name,r.stderr)

if __name__=='__main__':
    main()
