# SPDX-License-Identifier: Apache-2.0
"""Requires expressions and concrete empty unary fold substitution failures."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--compiler',required=True,type=Path)
    p.add_argument('--elf-host-linker',required=True,type=Path)
    a=p.parse_args()
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux','-std=c++20']
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'good.cpp'
        src.write_text("""
template<class A,class B> concept Same=__is_same(A,B);
template<class... Ts> concept Right=requires(Ts... xs){(xs+...);};
template<class... Ts> concept Left=requires(Ts... xs){(...+xs);};
template<class... Ts> concept Binary=requires(Ts... xs){(0+...+xs);};
template<class... Ts> concept Identity=requires(Ts... xs){
    {(bool(xs)&&...)}->Same<bool>;
    {(bool(xs)||...)}->Same<bool>;
    {(xs,...)}->Same<void>;
};
struct NoAdd {};
static_assert(Right<int,long> && Left<int,long>);
static_assert(!Right<> && !Left<>);
static_assert(!Right<NoAdd,NoAdd>);
static_assert(Binary<> && Binary<int,long>);
static_assert(Identity<>);
template<class... Ts> requires Right<Ts...> int choose(Ts... xs){return int((xs+...));}
template<class... Ts> int choose(Ts...){return 10;}
template<class... Ts> int identity(Ts... xs){return (0+...+xs);}
extern "C" int exercise(){return choose()+choose(2,3)+identity()+identity(4,5);}
""",encoding='ascii')
        obj=d/'good.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        host=d/'host.cpp'
        host.write_text('extern "C" int exercise();\nint main(){return exercise()==24?0:1;}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(host),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        negatives={
            'no_pack':('static_assert(requires {(1+...);});','a fold-expression without a pack to expand'),
            'empty_body':('template<class... Ts> int bad(Ts... xs){return (xs+...);}'
                          'int f(){return bad();}','an empty unary fold has no identity')
        }
        for name,(source,diag) in negatives.items():
            bad=d/(name+'.cpp')
            bad.write_text(source,encoding='ascii')
            r=subprocess.run([profile[0], "emit", "lowir", *profile[1:], str(bad), '-o', str(d/(name+'.lowir'))],
                             capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and diag in r.stderr,(name,r.stderr)

if __name__=='__main__':
    main()
