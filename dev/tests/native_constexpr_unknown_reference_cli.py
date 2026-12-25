# SPDX-License-Identifier: Apache-2.0
"""P2280R4 constant expression may use unknown reference without reading it."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

CLASSES="""
template<class T,unsigned long N> constexpr unsigned long count(T(&)[N]) {return N;}
int array_check(const int (&p)[3]){
    constexpr auto n=count(p);
    static_assert(n==3);
    return n+p[1];
}
struct X {
    int n;
    constexpr int fixed() const {return 7;}
    constexpr int read() const {return n;}
};
int member_check(const X& x){
    constexpr auto n=x.fixed();
    static_assert(n==7);
    return n+x.n;
}
constexpr int identity(const int&){return 9;}
int ref_check(const int& x){
    constexpr auto n=identity(x);
    static_assert(n==9);
    return n+x;
}
"""
BODY="""
extern "C" int exercise(int n) {
    const int a[3]={n,n+1,n+2};
    X x{n};
    return array_check(a)==n+4 && member_check(x)==n+7 && ref_check(n)==n+9 ? 0:1;
}
"""
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--compiler',required=True,type=Path)
    p.add_argument('--elf-host-linker',required=True,type=Path)
    a=p.parse_args()
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux','-std=c++23']
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'unknown-ref.cpp'
        src.write_text(CLASSES+BODY,encoding='ascii')
        obj=d/'unknown-ref.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,source in [('array_read','int bad(const int(&p)[3]){constexpr auto n=p[1];return n;}'),('member_read','int bad(const X& x){constexpr auto n=x.read();return n;}'),('pointer','int bad(const X* x){constexpr auto n=x->fixed();return n;}'),('address','int bad(const int& x){constexpr auto p=&x;return *p;}')]:
            bad=d/(name+'.cpp')
            bad.write_text(CLASSES+source+'\n',encoding='ascii')
            r=subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], str(bad)],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and ('constant expression' in r.stderr or 'constexpr' in r.stderr or 'unspecified object' in r.stderr or 'without static storage duration' in r.stderr),(name,r.stderr)
        print('NATIVE_CONSTEXPR_UNKNOWN_REFERENCE_PASS')
if __name__=='__main__':
    main()
