# SPDX-License-Identifier: Apache-2.0
"""Native Linux class ellipsis caller-temporary cleanup, no va_arg extraction."""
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
        src=d/'native.cpp'
        src.write_text("""
extern "C" void sink(int,...);
extern "C" int copies, destroyed;
template<bool B> struct X {
    int n;
    X(int x):n(x){}
    X(const X& rhs):n(rhs.n+10){++copies;}
    ~X()=default;
    ~X() requires B {destroyed+=n;}
};
extern "C" int exercise() {
    X<true> a(1);
    sink(1,a);
    if(destroyed!=11 || copies!=1)return 1;
    sink(2,X<true>(2));
    if(destroyed!=13 || copies!=1)return 2;
    void (*f)(int,...)=sink;
    f(3,a);
    if(destroyed!=24 || copies!=2)return 3;
    if(false) sink(6,a);
    if(destroyed!=24 || copies!=2)return 4;
    sink(5,X<false>(7));
    if(destroyed!=24 || copies!=2)return 5;
    return 0;
}
extern "C" int exercise_throw() {
    X<true> a(3);
    try { sink(4,a); }
    catch(int value) {
        return value==4 && destroyed==13 && copies==1 ? 0:1;
    }
    return 2;
}
""",encoding='ascii')
        obj=d/'native.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        host=d/'host.cpp'
        host.write_text("""
extern "C" {
int copies=0,destroyed=0,calls=0;
void sink(int tag,...) {
    ++calls;
    if(tag==4) throw tag;
}
int exercise();
int exercise_throw();
}
int main(){
    if(exercise()!=0||copies!=2||destroyed!=25||calls!=4)return 1;
    copies=destroyed=calls=0;
    if(exercise_throw()!=0||copies!=1||destroyed!=16||calls!=1)return 2;
    return 0;
}
""",encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(host),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)

if __name__=='__main__':
    main()
