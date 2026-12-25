# SPDX-License-Identifier: Apache-2.0
"""P0848R3 nonempty eligible copy/move set even with only other constrained members."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

CLASSES="""
template<bool B> struct Dtor {
    int n;
    Dtor()=default;
    Dtor(const Dtor&)=delete;
    Dtor& operator=(const Dtor&)=delete;
    ~Dtor()=default;
    ~Dtor() requires B=default;
};
template<bool B> struct Default {
    int n;
    Default()=default;
    Default() requires B=default;
    Default(const Default&)=delete;
    Default& operator=(const Default&)=delete;
};
template<bool B> struct AssignmentOnly {
    int n;
    AssignmentOnly()=default;
    AssignmentOnly(const AssignmentOnly&)=delete;
    AssignmentOnly& operator=(const AssignmentOnly&)=default;
    ~AssignmentOnly()=default;
    ~AssignmentOnly() requires B=default;
};
template<bool B> struct CopyOnly {
    int n;
    CopyOnly()=default;
    CopyOnly() requires B=default;
    CopyOnly(const CopyOnly&)=default;
    CopyOnly& operator=(const CopyOnly&)=delete;
};
template<bool B> struct Nontrivial {
    int n;
    Nontrivial()=default;
    Nontrivial(const Nontrivial&)=default;
    Nontrivial& operator=(const Nontrivial& rhs){n=rhs.n+1;return *this;}
    ~Nontrivial()=default;
    ~Nontrivial() requires B=default;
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
        src=d/'good.cpp'
        src.write_text(CLASSES+"""
static_assert(!__is_trivially_copyable(Dtor<false>) && !__is_trivially_copyable(Dtor<true>));
static_assert(!__is_trivial(Dtor<true>));
static_assert(!__is_trivially_copyable(Default<false>) && !__is_trivially_copyable(Default<true>));
static_assert(!__is_trivial(Default<true>));
static_assert(__is_trivially_copyable(AssignmentOnly<false>) && __is_trivially_copyable(AssignmentOnly<true>));
static_assert(__is_trivially_copyable(CopyOnly<false>) && __is_trivially_copyable(CopyOnly<true>));
static_assert(!__is_trivially_copyable(Nontrivial<true>));
static_assert(__is_trivially_destructible(Dtor<true>));
static_assert(__is_constructible(Default<true>));
extern "C" int exercise(){
    AssignmentOnly<true> a; a.n=3; AssignmentOnly<true> b; b=a;
    CopyOnly<true> c; c.n=4; CopyOnly<true> e(c);
    return b.n+e.n;
}
""",encoding='ascii')
        obj=d/'good.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        host=d/'host.cpp'
        host.write_text('extern "C" int exercise();\nint main(){return exercise()==7?0:1;}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(host),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,source,diag in [('wrong_trait','static_assert(__is_trivially_copyable(Dtor<true>));','static assertion failed'),
                                 ('deleted_copy','void bad(){Default<true> a; Default<true> b(a);}','deleted')]:
            bad=d/(name+'.cpp')
            bad.write_text(CLASSES+source,encoding='ascii')
            r=subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], str(bad)],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and diag in r.stderr,(name,r.stderr)

if __name__=='__main__':
    main()
