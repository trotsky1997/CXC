# SPDX-License-Identifier: Apache-2.0
"""P0848R3 nonempty eligible copy/move set of an unconstrained enclosing class."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

CLASSES = """
template<bool B> struct M {
    int n;
    M()=default;
    M(const M&) requires B = default;
    M(const M&)=delete;
    M& operator=(const M&) requires B = default;
    M& operator=(const M&)=delete;
};
template<bool B> struct Base : M<B> {};
template<bool B> struct Member { M<B> m; };
template<bool B> struct Arr { M<B> m[2]; };
struct Ordinary {
    Ordinary()=default;
    Ordinary(const Ordinary&)=delete;
    Ordinary& operator=(const Ordinary&)=delete;
};
struct AssignmentOnly {
    int n; AssignmentOnly()=default;
    AssignmentOnly(const AssignmentOnly&, int=0)=delete;
    AssignmentOnly& operator=(const AssignmentOnly&)=default;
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
static_assert(!__is_trivially_copyable(Base<false>));
static_assert(!__is_trivially_copyable(Member<false>));
static_assert(!__is_trivially_copyable(Arr<false>));
static_assert(!__is_trivial(Base<false>));
static_assert(!__is_pod(Member<false>));
static_assert(__is_trivially_copyable(Base<true>));
static_assert(__is_trivially_copyable(Member<true>));
static_assert(__is_trivially_copyable(Arr<true>));
static_assert(!__is_constructible(Base<false>,const Base<false>&));
static_assert(!__is_assignable(Member<false>&,const Member<false>&));
static_assert(!__is_trivially_copyable(Ordinary));
static_assert(__is_trivially_copyable(AssignmentOnly));
static_assert(!__is_constructible(AssignmentOnly,const AssignmentOnly&));
static_assert(__is_trivially_assignable(AssignmentOnly&,const AssignmentOnly&));
extern "C" int exercise() {
    Base<true> b; b.n=3; Base<true> c(b);
    Member<true> m; m.m.n=4; Member<true> n; n=m;
    Arr<true> a; a.m[0].n=5;a.m[1].n=6; Arr<true> z(a);
    AssignmentOnly u,v; u.n=7;v=u;
    return c.n+n.m.n+z.m[0].n+z.m[1].n+v.n;
}
""",encoding='ascii')
        obj=d/'trait.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise();\nint main(){return exercise()==25?0:1;}\n',encoding='ascii')
        exe=d/'trait'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,source in [('base','void bad(const Base<false>& x){Base<false> y(x);}'),
                            ('member','void bad(Member<false>& x,const Member<false>& y){x=y;}')]:
            bad=d/(name+'.cpp')
            bad.write_text(CLASSES+source+'\n',encoding='ascii')
            r=subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], str(bad)],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and 'deleted' in r.stderr,(name,r.stderr)
        print('INHERITED_COPY_EXISTENCE_PASS')
if __name__=='__main__':
    main()
