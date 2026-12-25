# SPDX-License-Identifier: Apache-2.0
"""Distinguish constraints without prematurely forming an irrelevant suffix."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

CLASSES="""
template<class T> concept Can=requires(T& x){x.get();};
template<Can T> using Ref=decltype(static_cast<T*>(nullptr)->get());
template<class T> concept Any=true;
struct NonConst {int get();};
struct Const {int get() const;};
struct Neither {};
template<class T> struct View {
    constexpr int f() const requires Can<const T> && Any<Ref<const T>> {return 1;}
    constexpr int f() const requires (!Can<const T>) && Can<T> && Any<Ref<T>> {return 2;}
};
template<class T> concept CanCall=requires(T x){x.f();};
template<class T> struct Single {
    constexpr int f() const requires Can<const T> && Any<Ref<const T>> {return 1;}
};
template<class T> struct Repeat {
    constexpr int f() const requires Can<T> && Any<Ref<T>>;
};
template<class T> constexpr int Repeat<T>::f() const
    requires Can<T> && Any<Ref<T>> {return 7;}
template<class T> concept Positive=sizeof(T)>0;
template<class T> concept Small=sizeof(T)==1;
template<class T> struct Choice {
    constexpr int f() const requires Positive<T> && Small<T>{return 3;}
    constexpr int f() const requires Positive<T> && (!Small<T>){return 4;}
};
"""
BODY="""
static_assert(View<Const>{}.f()==1);
static_assert(View<NonConst>{}.f()==2);
static_assert(!CanCall<View<Neither>>);
static_assert(!CanCall<Single<NonConst>>);
static_assert(Repeat<Const>{}.f()==7);
static_assert(Choice<char>{}.f()==3 && Choice<int>{}.f()==4);
extern "C" int exercise(){
    return View<Const>{}.f()+View<NonConst>{}.f()+Repeat<Const>{}.f()+
        Choice<char>{}.f()+Choice<int>{}.f();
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
        src=d/'constraints.cpp'
        src.write_text(CLASSES+BODY,encoding='ascii')
        obj=d/'constraints.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise();\nint main(){return exercise()==17?0:1;}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        bad=d/'bad.cpp'
        bad.write_text(CLASSES+'void bad(){View<Neither>{}.f();}\n',encoding='ascii')
        r=subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], str(bad)],capture_output=True,text=True,timeout=120)
        assert r.returncode!=0 and 'no viable function for the call' in r.stderr,r.stderr
        print('CONSTRAINT_EQUIVALENCE_SUFFIX_PASS')
if __name__=='__main__':
    main()
