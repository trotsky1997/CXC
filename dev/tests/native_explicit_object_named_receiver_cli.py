# SPDX-License-Identifier: Apache-2.0
"""Bounded named template explicit-object sole dependent reference receiver."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compiler',required=True,type=Path)
    parser.add_argument('--elf-host-linker',required=True,type=Path)
    args=parser.parse_args()
    profile=[str(args.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux','-std=c++23']
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        source=d/'named.cpp'
        source.write_text("""
struct S {
    int n;
    template<class T> constexpr int category(this T&& self){
        if constexpr (__is_same(T,S&)) return self.n+1;
        else if constexpr (__is_same(T,const S&)) return self.n+2;
        else return self.n+3;
    }
    template<class T> requires __is_same(T,S&)
    constexpr int bump(this T&& self){return ++self.n;}
    template<class T> constexpr int lvalue(this T& self){return self.n;}
};
constexpr bool check(int n){
    S s{n}; const S c{n+1};
    if(s.category()!=n+1 || c.category()!=n+3 || S{n+2}.category()!=n+5)return false;
    return s.bump()==n+1 && s.n==n+1 && c.lvalue()==n+1;
}
static_assert(check(7));
extern "C" int exercise(int n){return check(n)?0:1;}
""",encoding='ascii')
        obj=d/'named.o'
        result=subprocess.run(profile+['-c',str(source),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert result.returncode==0,result.stderr
        harness=d/'harness.cpp'
        harness.write_text('extern "C" int exercise(int); int main(){return exercise(17)||exercise(-5);}',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(args.elf_host_linker.resolve()),str(harness),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,body in {
            'constraint':'struct S{template<class T> requires __is_same(T,S&) int f(this T&&);}; int g(const S&s){return s.f();}',
            'lvalue_only':'struct S{template<class T> int f(this T&);}; int g(){return S{}.f();}',
            'static':'struct S{template<class T> static int f(this T&&);};',
            'qualifier':'struct S{template<class T> int f(this T&&) const;};',
            'written_arg_pending':'struct S{template<class T> int f(this T&&,int);};',
            'derived_pending':'struct B{template<class T> int f(this T&&);}; struct D:B{}; int g(D& d){return d.f();}'
        }.items():
            bad=d/(name+'.cpp');bad.write_text(body,encoding='ascii')
            result=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
            assert result.returncode!=0,(name,result.stderr)
        print('NATIVE_EXPLICIT_OBJECT_NAMED_RECEIVER_PASS')


if __name__=='__main__':
    main()
