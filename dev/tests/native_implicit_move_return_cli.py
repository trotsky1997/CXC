# SPDX-License-Identifier: Apache-2.0
"""P2266R3 C++23 implicit move of named rvalue parameters in return."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

CLASSES="""
constexpr int&& relay(int&& x){return x;}
constexpr decltype(auto) deduced(int&& x){return (x);}
constexpr decltype(auto) lvalue(int& x){return (x);}
static_assert(__is_same(decltype(deduced(1)),int&&));
int probe=0;
static_assert(__is_same(decltype(lvalue(probe)),int&));
struct C {
    int n;
    constexpr operator int() && {return n+1;}
    constexpr operator int() & {return n+2;}
};
constexpr int convert(C&& x){return x;}
constexpr int convert_lvalue(C& x){return x;}
struct Move {
    int n;
    constexpr Move(int x):n(x){}
    constexpr Move(Move&& x):n(x.n+10){}
    Move(Move&)=delete;
};
constexpr Move transfer(Move&& x){return x;}

"""
BODY="""
constexpr bool check(int n){
    int x=n;
    int&& a=relay(static_cast<int&&>(x));
    int&& b=deduced(static_cast<int&&>(x));
    int& c=lvalue(x);
    if(&a!=&x || &b!=&x || &c!=&x) return false;
    a+=1;
    if(b!=n+1 || c!=n+1) return false;
    C item{n};
    Move m(n);
    return convert(static_cast<C&&>(item))==n+1 && convert_lvalue(item)==n+2 &&
        transfer(static_cast<Move&&>(m)).n==n+10;
}
static_assert(check(4));
extern "C" int exercise(int n){return check(n)?0:1;}
"""
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--compiler',required=True,type=Path)
    p.add_argument('--elf-host-linker',required=True,type=Path)
    a=p.parse_args()
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux','-std=c++23']
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'implicit-move.cpp'
        src.write_text(CLASSES+BODY,encoding='ascii')
        obj=d/'implicit-move.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,source in [('to_lvalue','int& bad(int&& x){return x;}'),('only_lvalue','struct L{operator int() & {return 1;}}; int bad(L&& x){return x;}'),('copy_only','struct L{L(L&);}; L bad(L&& x){return x;}')]:
            bad=d/(name+'.cpp')
            bad.write_text(CLASSES+source+'\n',encoding='ascii')
            r=subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], str(bad)],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and ('conversion' in r.stderr or 'no viable' in r.stderr or 'no matching' in r.stderr),(name,r.stderr)
        print('NATIVE_IMPLICIT_MOVE_RETURN_PASS')
if __name__=='__main__':
    main()
