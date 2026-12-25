# SPDX-License-Identifier: Apache-2.0
"""Non-template operator candidates must satisfy associated constraints."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

CLASSES="""
template<class T> struct Proxy {
    T t;
    constexpr const Proxy& operator=(int x) const
        requires (__is_assignable(const T&,int)) {t=x;return *this;}
};
template<class T> concept CanAssign=requires(const T& x){x=3;};
template<bool B> struct Ops {
    constexpr int operator+(int x) const requires B{return x+10;}
    constexpr int operator+(int x) const {return x+20;}
    constexpr int operator-() const requires B{return -3;}
    constexpr int operator[](int x) const requires B{return x+2;}
    constexpr bool operator==(int x) const requires B{return x==4;}
};
template<class T> concept CanMinus=requires(T x){-x;};
template<class T> concept CanIndex=requires(T x){x[0];};
template<class T> concept CanCompare=requires(T x){x==4;4==x;x!=4;};
"""
BODY="""
static_assert(CanAssign<Proxy<int&>>);
static_assert(!CanAssign<Proxy<int>>);
static_assert(__is_assignable(const Proxy<int&>&,int));
static_assert(!__is_assignable(const Proxy<int>&,int));
static_assert(Ops<true>{}+2==12);
static_assert(Ops<false>{}+2==22);
static_assert(CanMinus<Ops<true>> && !CanMinus<Ops<false>>);
static_assert(CanIndex<Ops<true>> && !CanIndex<Ops<false>>);
static_assert(CanCompare<Ops<true>> && !CanCompare<Ops<false>>);
static_assert(-Ops<true>{}==-3 && Ops<true>{}[5]==7);
static_assert(4==Ops<true>{} && Ops<true>{}!=3);
constexpr bool check(){
    int n=1; const Proxy<int&> r{n};
    return &(r=9)==&r && n==9;
}
static_assert(check());
extern "C" int exercise(int n){
    int value=0;const Proxy<int&> r{value};
    const Proxy<int&>& out=(r=n);
    return &out==&r && value==n && Ops<true>{}+n==n+10 && Ops<false>{}+n==n+20 &&
        -Ops<true>{}==-3 && Ops<true>{}[n]==n+2 && 4==Ops<true>{} ? 0:1;
}
"""

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--compiler',required=True,type=Path)
    p.add_argument('--elf-host-linker',required=True,type=Path)
    a=p.parse_args()
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux','-std=c++20']
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'operators.cpp'
        src.write_text(CLASSES+BODY,encoding='ascii')
        obj=d/'operators.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,source in [
            ('assign','void bad(const Proxy<int>& x){x=3;}'),
            ('minus','int bad(Ops<false> x){return -x;}'),
            ('index','int bad(Ops<false> x){return x[0];}'),
            ('compare','bool bad(Ops<false> x){return 4==x;}')]:
            bad=d/(name+'.cpp')
            bad.write_text(CLASSES+source+'\n',encoding='ascii')
            r=subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], str(bad)],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0,(name,r.stderr)
            if name=='assign':
                assert 'no viable assignment operator' in r.stderr,r.stderr
        print('CONSTRAINED_OPERATOR_VIABILITY_PASS')
if __name__=='__main__':
    main()
