# SPDX-License-Identifier: Apache-2.0
"""Non-type generic-lambda pack and surrounding captured value-pack fold."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX = """template<unsigned... I> struct Seq {};
"""
SINGLE = """
constexpr bool check(){
    auto f=[]<unsigned... I>(Seq<I...>){return ((I<3)&&...);};
    return f(Seq<0,1>{}) && !f(Seq<0,3>{}) && f(Seq<>{});
}
static_assert(check());
extern "C" int exercise(int){return check()?0:1;}
"""
NESTED = """
template<class... V> constexpr bool check(V... v){
    auto pred=[](unsigned i,int x){return x==static_cast<int>(i)+1;};
    auto f=[&]<unsigned... I>(Seq<I...>){return (pred(I,v)&&...);};
    return f(Seq<0,1>{});
}
template<class... V> constexpr bool copy_check(V... v){
    auto f=[=]<unsigned... I>(Seq<I...>){return ((v==static_cast<int>(I)+1)&&...);};
    return f(Seq<0,1>{});
}
static_assert(copy_check(1,2));
static_assert(!copy_check(1,3));
static_assert(check(1,2));
static_assert(!check(1,3));
extern "C" int exercise(int n){return check(1,2) && !check(n,n) && copy_check(1,2) && !copy_check(n,n)?0:1;}
"""
INVALID = """
bool bad(){
    auto f=[]<class... I>(I...){return ((I+1)&&...);};
    return f(1,2);
}
"""
UNCAPTURED = """
template<class... V> bool test(V... v){
    auto f=[]<unsigned... I>(Seq<I...>){return ((v==I)&&...);};
    return f(Seq<0,1>{});
}
bool bad(){return test(0,1);}
"""
NAKED = """
template<class... V> bool test(V... v){
    auto f=[&]<unsigned... I>(Seq<I...>){return v==0;};
    return f(Seq<0,1>{});
}
bool bad(){return test(0,1);}
"""
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--compiler',required=True,type=Path)
    p.add_argument('--elf-host-linker',required=True,type=Path)
    a=p.parse_args()
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux','-std=c++23']
    failed=[]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        for name,body,good in [('single',SINGLE,True),('paired',NESTED,True),('type_not_value',INVALID,False),('uncaptured',UNCAPTURED,False),('unexpanded',NAKED,False)]:
            src=d/(name+'.cpp');obj=d/(name+'.o')
            src.write_text(PREFIX+body,encoding='ascii')
            r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=60)
            print(name,r.returncode,r.stderr,flush=True)
            if good:
                if r.returncode!=0:
                    failed.append(name)
                    continue
                h=d/'host.cpp';h.write_text('extern "C" int exercise(int);int main(){return exercise(17)||exercise(-5);}',encoding='ascii')
                exe=d/'test'
                subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
                subprocess.run([str(exe)],check=True,timeout=20)
            elif r.returncode==0:
                failed.append(name)
        assert not failed,failed
        print('NATIVE_GENERIC_LAMBDA_NONTYPE_PACK_FOLD_PASS')
if __name__=='__main__':
    main()
