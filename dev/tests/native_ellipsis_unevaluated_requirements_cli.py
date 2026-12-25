# SPDX-License-Identifier: Apache-2.0
"""C++20 ellipsis temporary restrictions in unevaluated requirements."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

CLASSES="""
extern "C" void sink(int,...);
extern "C" void sink_noexcept(int,...) noexcept;
template<class T> concept Can=requires(T& t){sink(0,t);};
template<class T> concept CanTemporary=requires{sink(0,T{});};
template<class T> concept Nothrow=requires(T& t){{sink_noexcept(0,t)} noexcept;};
template<bool B> struct D {
    int n;
    D()=default;
    D(const D&)=default;
    ~D()=default;
    ~D() requires B=delete;
};
struct NoCopy {NoCopy(const NoCopy&)=delete;};
struct Private {Private(const Private&)=default;private:~Private()=default;};
struct DeclOnly {DeclOnly(const DeclOnly&);~DeclOnly();};
struct NoMove {NoMove()=default;NoMove(const NoMove&)=delete;NoMove(NoMove&&)=delete;};
struct ThrowCopy {ThrowCopy(const ThrowCopy&);};
struct SafeCopy {SafeCopy(const SafeCopy&) noexcept;};
template<class T> struct Deferred {Deferred(const Deferred&){static_assert(sizeof(T)>1);}};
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
static_assert(Can<D<false>>);
static_assert(!Can<D<true>>);
static_assert(!Can<NoCopy>);
static_assert(!Can<Private>);
static_assert(Can<DeclOnly>);
static_assert(Can<Deferred<char>>);
static_assert(CanTemporary<NoMove>);
static_assert(!Nothrow<ThrowCopy>);
static_assert(Nothrow<SafeCopy>);
extern "C" void exercise(){D<false> d;d.n=5;sink(3,d);}
""",encoding='ascii')
        obj=d/'good.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        # DeclOnly / Deferred constructors were only tested in requires
        # expressions: no actual references to their definitions may remain.
        host=d/'host.cpp'
        host.write_text('extern "C" {int called=0;void sink(int tag,...){called+=tag;}void exercise();}\n'
                        'int main(){exercise();return called==3?0:1;}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(host),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,source,diag in [
            ('deleted_dtor','using T=decltype(sink(0,*static_cast<D<true>*>(nullptr)));','deleted'),
            ('deleted_copy','using T=decltype(sink(0,*static_cast<NoCopy*>(nullptr)));','deleted'),
            ('private_dtor','using T=decltype(sink(0,*static_cast<Private*>(nullptr)));','inaccessible member'),
        ]:
            bad=d/(name+'.cpp')
            bad.write_text(CLASSES+source,encoding='ascii')
            r=subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], str(bad)],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and diag in r.stderr,(name,r.stderr)

if __name__=='__main__':
    main()
