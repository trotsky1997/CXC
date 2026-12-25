# SPDX-License-Identifier: Apache-2.0
"""P0848R3 prospective destructor selection in real union variants."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

CLASSES = """
int destructions=0;
template<bool B> struct Member {
    int i;
    constexpr Member(int x):i(x){}
    ~Member() requires B = default;
    ~Member(){++destructions;}
};
template<bool B> union Storage {
    Member<B> m;
    constexpr Storage(int x):m(x){}
    ~Storage() requires B = default;
    ~Storage(){m.~Member<B>();}
};
template<bool B> union Deleted {
    Member<B> m;
    ~Deleted() requires (!B) = default;
    ~Deleted() {}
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
        src=d/'union.cpp'
        src.write_text(CLASSES+"""
static_assert(__is_trivially_copyable(Storage<true>));
static_assert(!__is_trivially_copyable(Storage<false>));
static_assert(__is_trivially_destructible(Storage<true>));
static_assert(!__is_trivially_destructible(Storage<false>));
static_assert(!__is_destructible(Deleted<false>));
static_assert(__is_destructible(Deleted<true>));
extern "C" int exercise() {
    destructions=0;
    int result=0;
    {
        Storage<true> x(3);
        Storage<false> y(4);
        result=x.m.i+y.m.i;
    }
    return result+10*destructions;
}
""",encoding='ascii')
        obj=d/'union.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise();\nint main(){return exercise()==17?0:1;}\n',encoding='ascii')
        exe=d/'union'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        bad=d/'bad.cpp'
        bad.write_text(CLASSES+'void bad(Deleted<false>* p){p->~Deleted<false>();}\n',encoding='ascii')
        r=subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], str(bad)],capture_output=True,text=True,timeout=120)
        assert r.returncode!=0 and 'deleted' in r.stderr,r.stderr
        print('CONSTRAINED_UNION_DESTRUCTOR_PASS')
if __name__=='__main__':
    main()
