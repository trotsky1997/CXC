# SPDX-License-Identifier: Apache-2.0
"""Evaluated class ellipsis arguments must have usable selected destructors."""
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
        good=d/'good.cpp'
        good.write_text("""
extern "C" void sink(int,...);
extern "C" int copies;
template<bool B> struct D {
    int n;
    D(int x):n(x){}
    D(const D&) requires B = default;
    D(const D& rhs):n(rhs.n+1){++copies;}
    ~D()=default;
};
template<bool B> struct Choice {
    int n;
    Choice(int x):n(x){}
    Choice(const Choice&)=default;
    ~Choice()=default;
    ~Choice() requires B = delete;
};
struct Private {
    int n;
    Private(int x):n(x){}
    Private(const Private&)=default;
    static void allowed() {Private p(3);sink(3,p);}
private:
    ~Private()=default;
};
extern "C" void exercise() {
    D<true> a(1); D<false> b(2); Choice<false> c(4);
    sink(1,a);
    sink(2,b);
    Private::allowed();
    sink(4,c);
    sink(5,Choice<false>(5));
}
""",encoding='ascii')
        obj=d/'good.o'
        r=subprocess.run(profile+['-c',str(good),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        host=d/'host.cpp'
        # The receiver deliberately ignores the ellipsis. This tests
        # destruction accessibility and actual copy/sink effects, not
        # cross-compiler va_arg decoding of implementation-defined classes.
        host.write_text('extern "C" { int copies=0; int calls=0; int sum=0; '
                        'void sink(int tag,...){++calls;sum+=tag;} }\n'
                        'extern "C" void exercise();\n'
                        'int main(){exercise();return copies==1&&calls==5&&sum==15?0:1;}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(host),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        negatives={
            'private':('struct D {D(const D&)=default; private: ~D()=default;};'
                       'void bad(D& d){sink(0,d);}', 'inaccessible member'),
            'selected_deleted':('template<bool B> struct D {D(const D&)=default; ~D()=default;'
                                '~D() requires B = delete;}; void bad(D<true>& d){sink(0,d);}',
                                'use of a deleted function'),
        }
        for name,(source,diagnostic) in negatives.items():
            bad=d/(name+'.cpp')
            bad.write_text('extern void sink(int,...);\n'+source,encoding='ascii')
            r=subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], str(bad)],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and diagnostic in r.stderr,(name,r.stderr)

if __name__=='__main__':
    main()
