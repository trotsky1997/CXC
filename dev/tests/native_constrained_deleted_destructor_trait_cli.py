# SPDX-License-Identifier: Apache-2.0
"""P0848R3 selected prospective destructor must be non-deleted for class traits."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

CLASSES="""
template<bool B> struct D {
    int n;
    ~D()=default;
    ~D() requires B=delete;
};
template<bool B> struct R {
    int n;
    ~R() requires B=default;
    ~R()=delete;
};
struct Sub { ~Sub()=delete; };
template<bool B> struct S {
    Sub sub;
    ~S() requires B=default;
    ~S()=default;
};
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
static_assert(__is_trivially_copyable(D<false>));
static_assert(!__is_trivially_copyable(D<true>));
static_assert(__is_trivially_copyable(R<true>));
static_assert(!__is_trivially_copyable(R<false>));
static_assert(__is_trivial(D<false>) && __is_trivial(R<true>));
static_assert(!__is_trivial(D<true>) && !__is_trivial(R<false>));
static_assert(!__is_destructible(D<true>) && !__is_destructible(R<false>));
static_assert(!__is_trivially_copyable(S<true>) && !__is_trivially_copyable(S<false>));
static_assert(!__is_destructible(S<true>) && !__is_destructible(S<false>));
extern "C" int exercise() {
    D<false> a; a.n=3; D<false> b(a);
    R<true> c; c.n=4; R<true> e(c);
    return b.n+e.n;
}
""",encoding='ascii')
        obj=d/'trait.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        host=d/'host.cpp'
        host.write_text('extern "C" int exercise();\nint main(){return exercise()==7?0:1;}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(host),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,source in [('selected','void bad(){D<true> x;}'),
                            ('fallback','void bad(){R<false> x;}')]:
            invalid=d/(name+'.cpp')
            invalid.write_text(CLASSES+source,encoding='ascii')
            r=subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], str(invalid)],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and 'deleted' in r.stderr,(name,r.stderr)

if __name__=='__main__':
    main()
