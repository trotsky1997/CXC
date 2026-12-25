# SPDX-License-Identifier: Apache-2.0
"""P0848R3 inherited subobject eligibility and implicit copy triviality."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

CLASSES = """
int copies=0;
int assignments=0;
template<bool B> struct M {
    int n;
    M()=default;
    M(const M&) requires B = default;
    M(const M& other):n(other.n){++copies;}
    M& operator=(const M&) requires B = default;
    M& operator=(const M& other){n=other.n;++assignments;return *this;}
};
template<bool B> struct Outer: M<B> { M<B> m; };
template<bool B> struct K {
    int n;
    K()=default;
    K(const K&) requires B = default;
    K(const K&)=delete;
};
template<bool B> struct Inherited: K<B> { K<B> m; };
"""

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--compiler',required=True,type=Path)
    p.add_argument('--elf-host-linker',required=True,type=Path)
    a=p.parse_args()
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux','-std=c++20']
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'subobject.cpp'
        src.write_text(CLASSES+"""
static_assert(__is_trivially_copyable(Outer<true>));
static_assert(!__is_trivially_copyable(Outer<false>));
static_assert(__is_trivially_constructible(Outer<true>, const Outer<true>&));
static_assert(!__is_trivially_constructible(Outer<false>, const Outer<false>&));
static_assert(__is_trivially_assignable(Outer<true>&, const Outer<true>&));
static_assert(!__is_trivially_assignable(Outer<false>&, const Outer<false>&));
static_assert(__is_constructible(Inherited<true>, const Inherited<true>&));
static_assert(!__is_constructible(Inherited<false>, const Inherited<false>&));
extern "C" int exercise() {
    copies=assignments=0;
    Outer<true> t;
    t.n=1;t.m.n=2;
    Outer<true> u(t);
    t=u;
    Outer<false> f;
    f.n=3; f.m.n=4;
    Outer<false> g(f);
    f=g;
    return u.n+u.m.n+g.n+g.m.n+10*copies+100*assignments;
}
""",encoding='ascii')
        obj=d/'subobject.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise();\nint main(){return exercise()==230?0:1;}\n',encoding='ascii')
        exe=d/'subobject'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        bad=d/'bad.cpp'
        bad.write_text(CLASSES+'void bad(const Inherited<false>& x){Inherited<false> y(x);}\n',encoding='ascii')
        r=subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], str(bad)],capture_output=True,text=True,timeout=120)
        assert r.returncode!=0 and 'deleted' in r.stderr,r.stderr
        print('CONSTRAINED_SUBOBJECT_COPY_PASS')
if __name__=='__main__':
    main()
