# SPDX-License-Identifier: Apache-2.0
"""C++20 canonical concept-atom mapping and subsumption acceptance slice."""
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
        src=d/'normalization.cpp'
        src.write_text("""
template<class T> concept A=sizeof(T)>0;
template<class T> concept Four=sizeof(T)==4;
template<class T> concept Eight=sizeof(T)==8;
template<class T> concept Both=A<T> && Four<T>;
template<class T> concept Either=A<T> && (Four<T> || Eight<T>);
template<class T> requires Either<T> int select(T){return 1;}
template<class T> requires Both<T> int select(T){return 2;}

template<class T> concept Pointer=A<T*> && Four<T>;
template<class T> requires A<T*> int pointer(T){return 1;}
template<class T> requires Pointer<T> int pointer(T){return 2;}

template<int N> concept Positive=N>0;
template<int N> concept Bigger=Positive<N+1> && N>1;
template<int N> requires Positive<N+1> int value(){return 1;}
template<int N> requires Bigger<N> int value(){return 2;}

template<class... Ts> concept All=(A<Ts>&&...);
template<class... Ts> concept Nonempty=All<Ts...> && (sizeof...(Ts)>0);
template<class... Ts> requires All<Ts...> int pack(Ts...){return 1;}
template<class... Ts> requires Nonempty<Ts...> int pack(Ts...){return 2;}

extern "C" int exercise(){
    return select(1)==2 && select(1L)==1 &&
        pointer(1)==2 && pointer(1L)==1 &&
        value<1>()==1 && value<2>()==2 &&
        pack()==1 && pack(1)==2 ? 0:1;
}
""",encoding='ascii')
        obj=d/'normalization.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        host=d/'host.cpp'
        host.write_text('extern "C" int exercise();\nint main(){return exercise();}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(host),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        negatives={
            'different_mapping':"""
template<class T> concept A=sizeof(T)>0;
template<class T> requires A<T*> int f(T){return 1;}
template<class T> requires A<T> int f(T){return 2;}
int g(){return f(1);}
""",
            'different_atoms':"""
template<class T> concept A=sizeof(T)>0;
template<class T> concept B=sizeof(T)>0;
template<class T> requires A<T> int f(T){return 1;}
template<class T> requires B<T> int f(T){return 2;}
int g(){return f(1);}
""",
            # C++20 folds of two distinct type constraints are distinct
            # atomic constraints. The C++26 fold-ordering change is not
            # imported into this edition.
            'distinct_cxx20_folds':"""
template<class T> concept A=sizeof(T)>0;
template<class T> concept B=A<T> && sizeof(T)==4;
template<A... Ts> int f(Ts...){return 1;}
template<B... Ts> int f(Ts...){return 2;}
int g(){return f(1);}
""",
        }
        for name,source in negatives.items():
            bad=d/(name+'.cpp')
            bad.write_text(source,encoding='ascii')
            r=subprocess.run([profile[0], "emit", "lowir", *profile[1:], str(bad), '-o', str(d/(name+'.lowir'))],
                             capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and 'ambiguous call to overloaded function' in r.stderr,(name,r.stderr)

if __name__=='__main__':
    main()
