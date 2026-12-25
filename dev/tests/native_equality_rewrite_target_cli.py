# SPDX-License-Identifier: Apache-2.0
"""P2468R2 C++23 equality rewrite corresponding inequality."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

CLASSES="""
struct Match {
    int n;
    constexpr bool operator==(int x) const {return n==x;}
    constexpr bool operator!=(int x) const {return n!=x;}
};
struct Alone {
    int n;
    constexpr bool operator==(int x) const {return n==x;}
};
struct RefDifferent {
    int n;
    constexpr bool operator==(int x) const {return n==x;}
    constexpr bool operator!=(int x) & {return n!=x;}
};
struct Deleted {
    constexpr bool operator==(int x) const {return x==1;}
    bool operator!=(int) const=delete;
};
struct Different {
    int n;
    constexpr bool operator==(int x) const {return n==x;}
    constexpr bool operator!=(long x) const {return n!=x;}
};
namespace Ns{
struct M {int n;};
constexpr bool operator==(M a,int n){return a.n==n;}
constexpr bool operator!=(M a,int n){return a.n!=n;}
struct A {int n;};
constexpr bool operator==(A a,int n){return a.n==n;}
}
"""
BODY="""
constexpr bool check(int n){
    Match m{n}; Alone a{n}; Different d{n}; Ns::M x{n}; Ns::A y{n}; RefDifferent r{n};
    return m==n && m!=n+1 && n==a && n+1!=a && n==d && n==r && Deleted{}==1 &&
        x==n && x!=n+1 && n==y && n+1!=y;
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
        src=d/'rewrite-target.cpp'
        src.write_text(CLASSES+BODY,encoding='ascii')
        obj=d/'rewrite-target.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,source in [('member_eq','bool bad(){return 1==Match{1};}'),('member_ne','bool bad(){return 1!=Match{1};}'),('namespace_eq','bool bad(){return 1==Ns::M{1};}'),('namespace_ne','bool bad(){return 1!=Ns::M{1};}'),('deleted_ne','bool bad(){return 1==Deleted{};}')]:
            bad=d/(name+'.cpp')
            bad.write_text(CLASSES+source+'\n',encoding='ascii')
            r=subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], str(bad)],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and ('operands' in r.stderr or 'overload' in r.stderr or 'comparison' in r.stderr),(name,r.stderr)
        print('NATIVE_EQUALITY_REWRITE_TARGET_PASS')
if __name__=='__main__':
    main()
