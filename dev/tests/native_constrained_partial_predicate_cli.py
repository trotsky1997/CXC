# SPDX-License-Identifier: Apache-2.0
"""Constrained partial specialization predicate template vs non-template call."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

VALID = """
template<int N> constexpr bool pred(){return N==1;}
template<int N> struct X{static constexpr int v=0;};
template<int N> requires (pred<N>()) struct X<N>{static constexpr int v=1;};
static_assert(X<1>::v==1);
static_assert(X<2>::v==0);
extern "C" int exercise(int n){return n==1?X<1>::v:X<2>::v;}
"""
STRUCTURAL = """
template<class T> struct Box{T n;};
template<Box N> constexpr bool pred(){return N.n==1;}
template<Box N> struct X{static constexpr int v=0;};
template<Box N> requires (pred<N>()) struct X<N>{static constexpr int v=1;};
static_assert(X<Box<int>{1}>::v==1);
static_assert(X<Box<int>{2}>::v==0);
extern "C" int exercise(int n){return n==1?X<Box<int>{1}>::v:X<Box<int>{2}>::v;}
"""
INVALID = """
constexpr bool pred(int x){return x==1;}
template<int N> struct X{static constexpr int v=0;};
template<int N> requires (pred<N>()) struct X<N>{static constexpr int v=1;};
"""
INVALID_STRUCTURAL = """
template<class T> struct Box{T n;};
constexpr bool pred(Box<int> x){return x.n==1;}
template<Box N> struct X{static constexpr int v=0;};
template<Box N> requires (pred<N>()) struct X<N>{static constexpr int v=1;};
"""
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--compiler',required=True,type=Path)
    p.add_argument('--elf-host-linker',required=True,type=Path)
    a=p.parse_args()
    cmd=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux','-std=c++23']
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        for name,body,valid in [('integer_template',VALID,True),('structural_template',STRUCTURAL,True),
                                ('integer_nontemplate',INVALID,False),('structural_nontemplate',INVALID_STRUCTURAL,False)]:
            src=d/(name+'.cpp');obj=d/(name+'.o');src.write_text(body,encoding='ascii')
            r=subprocess.run(cmd+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=60)
            print(name,r.returncode,r.stderr,flush=True)
            if valid:
                assert r.returncode==0,(name,r.stderr)
                h=d/'host.cpp'; h.write_text('extern "C" int exercise(int);int main(){return exercise(1)!=1||exercise(2)!=0;}',encoding='ascii')
                exe=d/'test'
                subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
                subprocess.run([str(exe)],check=True,timeout=20)
            else:
                assert r.returncode!=0,(name,r.stderr)
        print('NATIVE_CONSTRAINED_PARTIAL_PREDICATE_PASS')
if __name__=='__main__':
    main()
