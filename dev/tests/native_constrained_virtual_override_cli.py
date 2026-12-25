# SPDX-License-Identifier: Apache-2.0
"""C++20 virtual members cannot have trailing requires-clauses, even implicitly."""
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
struct Base {virtual int f(){return 1;} virtual ~Base()=default;};
template<class T> concept Valid=sizeof(T)>0;
template<Valid T> struct D: Base {int f() override{return 2;}};
template<bool B> struct H: Base {int f(int n) requires B {return n+3;}};
struct Nonvirtual {int f(){return 1;}};
template<class B> struct X:B {int f() requires true{return 4;}};
extern "C" int exercise(){
    D<int> d; Base& b=d; H<true> h; H<false> k; Base& base=k;
    X<Nonvirtual> x;
    return b.f()+h.f(2)+base.f()+x.f();
}
""",encoding='ascii')
        obj=d/'good.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        host=d/'host.cpp'
        host.write_text('extern "C" int exercise();\nint main(){return exercise()==12?0:1;}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(host),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        bad={
            'explicit':'template<bool B> struct D{virtual void f() requires B {}}; static_assert(sizeof(D<true>)>0);',
            'implicit':'struct Base{virtual void f(){}}; template<bool B> struct D:Base{void f() requires B {}};'
                       'static_assert(sizeof(D<true>)>0);',
            'unsatisfied':'struct Base{virtual void f(){}}; template<bool B> struct D:Base{void f() requires B {}};'
                          'static_assert(sizeof(D<false>)>0);',
            'dependent':'struct Base{virtual void f(){}}; template<class B> struct D:B{void f() requires true {}};'
                        'static_assert(sizeof(D<Base>)>0);',
            'dtor':'struct Base{virtual ~Base(){}}; template<bool B> struct D:Base{~D()=default;~D() requires B {}};'
                   'static_assert(sizeof(D<true>)>0);',
            'dtor_unsatisfied':'struct Base{virtual ~Base(){}}; template<bool B> struct D:Base{~D() requires B {}~D()=default;};'
                               'static_assert(sizeof(D<false>)>0);',
        }
        for name,source in bad.items():
            f=d/(name+'.cpp')
            f.write_text(source,encoding='ascii')
            r=subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], str(f)],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and 'a virtual function cannot have a requires-clause' in r.stderr,(name,r.stderr)

if __name__=='__main__':
    main()
