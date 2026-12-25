# SPDX-License-Identifier: Apache-2.0
"""P0848R3 class property when an implicit enclosing destructor is deleted."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

CLASSES = """
template<bool B> struct M {
    int n;
    ~M() requires B = delete;
    ~M()=default;
};
template<bool B> struct Base : M<B> {};
template<bool B> struct Member { M<B> m; };
template<bool B> struct Arr { M<B> m[2]; };
struct Ordinary { ~Ordinary()=delete; };
"""

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--compiler',required=True,type=Path)
    p.add_argument('--elf-host-linker',required=True,type=Path)
    a=p.parse_args()
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux','-std=c++20']
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'trait.cpp'
        src.write_text(CLASSES+"""
static_assert(!__is_trivially_copyable(Base<true>));
static_assert(!__is_trivially_copyable(Member<true>));
static_assert(!__is_trivially_copyable(Arr<true>));
static_assert(!__is_trivial(Base<true>));
static_assert(!__is_trivial(Member<true>));
static_assert(!__is_pod(Arr<true>));
static_assert(!__is_destructible(Base<true>));
static_assert(!__is_destructible(Member<true>));
static_assert(!__is_destructible(Arr<true>));
static_assert(__is_trivially_copyable(Base<false>));
static_assert(__is_trivially_copyable(Member<false>));
static_assert(__is_trivially_copyable(Arr<false>));
static_assert(__is_trivial(Base<false>));
static_assert(__is_trivial(Member<false>));
static_assert(__is_pod(Arr<false>));
static_assert(__is_destructible(Base<false>));
static_assert(__is_destructible(Member<false>));
static_assert(__is_destructible(Arr<false>));
static_assert(!__is_trivially_copyable(Ordinary));
extern "C" int exercise() {
    Base<false> b; b.n=3; Base<false> c(b);
    Member<false> m; m.m.n=4; Member<false> n(m);
    Arr<false> a; a.m[0].n=5;a.m[1].n=6; Arr<false> z(a);
    return c.n+n.m.n+z.m[0].n+z.m[1].n;
}
""",encoding='ascii')
        obj=d/'trait.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise();\nint main(){return exercise()==18?0:1;}\n',encoding='ascii')
        exe=d/'trait'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,kind in [('base','Base'),('member','Member'),('array','Arr')]:
            bad=d/(name+'.cpp')
            bad.write_text(CLASSES+'void bad(){'+kind+'<true> x;}\n',encoding='ascii')
            r=subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], str(bad)],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and 'deleted' in r.stderr,(name,r.stderr)
        print('INHERITED_CONSTRAINED_DELETED_DTOR_PASS')
if __name__=='__main__':
    main()
