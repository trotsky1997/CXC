# SPDX-License-Identifier: Apache-2.0
"""P0848R3 default constructor eligibility is a type property."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

CLASSES = """
template<bool B> struct D {
    int n;
    D() requires B = default;
    D(int x=7):n(x){}
};
template<bool B> struct R {
    int n;
    R(int x=7):n(x){}
    R() requires B = default;
};
template<bool B> struct Opposite {
    int n;
    Opposite()=default;
    Opposite(int x=9) requires B:n(x){}
};
template<bool B> struct Deleted {
    int& n;
    Deleted() requires B = default;
    Deleted(int& x):n(x){}
};
template<bool B> struct Blocked {
    int n;
    Blocked()=default;
    Blocked(int x=9) requires B = delete;
};
"""
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--compiler', required=True, type=Path)
    p.add_argument('--elf-host-linker', required=True, type=Path)
    a=p.parse_args()
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux','-std=c++20']
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'trait.cpp'
        src.write_text(CLASSES+"""
static_assert(__is_trivial(D<true>));
static_assert(__is_trivial(R<true>));
static_assert(__is_pod(D<true>));
static_assert(!__is_trivially_constructible(D<true>));
static_assert(!__is_constructible(D<true>));
static_assert(!__is_trivial(D<false>));
static_assert(!__is_trivial(R<false>));
static_assert(__is_trivial(Opposite<false>));
static_assert(!__is_trivial(Opposite<true>));
static_assert(!__is_trivial(Deleted<true>));
static_assert(__is_trivial(Blocked<false>));
static_assert(!__is_trivial(Blocked<true>));
extern "C" int exercise() {
    D<true> d(5); R<true> r(6);
    D<false> x; R<false> y;
    Opposite<true> z(8);
    return d.n+r.n+x.n+y.n+z.n;
}
""",encoding='ascii')
        obj=d/'trait.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise();\nint main(){return exercise()==33?0:1;}\n',encoding='ascii')
        exe=d/'trait'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        bad=d/'ambiguous.cpp'
        bad.write_text(CLASSES+'void bad(){D<true> d;}\n',encoding='ascii')
        r=subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], str(bad)],capture_output=True,text=True,timeout=120)
        assert r.returncode!=0 and 'ambiguous default constructor' in r.stderr,r.stderr

if __name__=='__main__':
    main()
