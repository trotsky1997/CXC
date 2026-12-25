# SPDX-License-Identifier: Apache-2.0
"""Explicit copy constructor direct selection, conditional implicit control."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

CLASSES="""
template<bool Explicit> struct Copy {
    int n;
    constexpr Copy(int x):n(x){}
    constexpr explicit(Explicit) Copy(const Copy& x):n(x.n+1){}
};
using E=Copy<true>;
using I=Copy<false>;
struct Plain {
    int n;
    constexpr Plain(int x):n(x){}
    constexpr explicit Plain(const Plain& x):n(x.n+2){}
};
constexpr int consume(I x){return x.n;}
"""
BODY="""
constexpr bool check(int n){
    E a(n); E b(a); E c{a};
    I i(n); I j=i; I k={i};
    Plain p(n); Plain q(p); Plain r{p};
    return b.n==n+1 && c.n==n+1 &&
        j.n==n+1 && k.n==n+1 && consume(i)==n+1 &&
        q.n==n+2 && r.n==n+2 && a.n==n && i.n==n;
}
static_assert(check(4));
extern "C" int exercise(int n){return check(n)?0:1;}
"""
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--compiler',required=True,type=Path)
    p.add_argument('--elf-host-linker',required=True,type=Path)
    a=p.parse_args()
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux','-std=c++20']
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'explicit-copy.cpp'
        src.write_text(CLASSES+BODY,encoding='ascii')
        obj=d/'explicit-copy.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,source in [('copy','void bad(E& a){E b=a;}'),('copy_list','void bad(E& a){E b={a};}'),('argument','void consume_e(E); void bad(E& a){consume_e(a);}'),('plain_copy','void bad(Plain& a){Plain b=a;}')]:
            bad=d/(name+'.cpp')
            bad.write_text(CLASSES+source+'\n',encoding='ascii')
            r=subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], str(bad)],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and ('explicit' in r.stderr or 'no viable' in r.stderr or 'cannot convert' in r.stderr),(name,r.stderr)
        print('NATIVE_EXPLICIT_COPY_INITIALIZATION_PASS')
if __name__=='__main__':
    main()
