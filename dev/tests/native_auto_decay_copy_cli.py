# SPDX-License-Identifier: Apache-2.0
"""P0849R8 C++23 auto(x) / auto{x} bounded decay copy."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

CLASSES="""
struct Item {
    int n;
    constexpr Item(int x):n(x){}
    constexpr explicit Item(const Item& x):n(x.n+1){}
};
struct Noncopy {
    Noncopy()=default;
    Noncopy(const Noncopy&)=delete;
};
constexpr int inc(int a){return a+1;}
"""
BODY="""
constexpr bool check(int n){
    const int x=n;
    static_assert(__is_same(decltype(auto(x)),int));
    static_assert(__is_same(decltype(auto{x}),int));
    auto v=auto(x);
    auto w=auto{x};
    int a[2]={n,n+1};
    static_assert(__is_same(decltype(auto(a)),int*));
    static_assert(__is_same(decltype(auto(inc)),int(*)(int)));
    auto ptr=auto(a);
    auto fn=auto(inc);
    Item i(n);
    auto p=auto(i);
    auto q=auto{i};
    return v==n && w==n && ptr[1]==n+1 && fn(n)==n+1 &&
        p.n==n+1 && q.n==n+1 && i.n==n;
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
        src=d/'auto-copy.cpp'
        src.write_text(CLASSES+BODY,encoding='ascii')
        obj=d/'auto-copy.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,source in [('deleted','void bad(Noncopy& a){(void)auto(a);}'),('multiple','void bad(){(void)auto{1,2};}'),('empty','void bad(){(void)auto();}'),('void','void f(); void bad(){(void)auto(f());}')]:
            bad=d/(name+'.cpp')
            bad.write_text(CLASSES+source+'\n',encoding='ascii')
            r=subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], str(bad)],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and ('auto cast' in r.stderr or 'deleted' in r.stderr),(name,r.stderr)
        print('NATIVE_AUTO_DECAY_COPY_PASS')
if __name__=='__main__':
    main()
