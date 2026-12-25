# SPDX-License-Identifier: Apache-2.0
"""Dependent bare variable-template operand is substitution failure."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

CLASSES="""
template<class A,class... T> concept Simple=A::flag || A::template flag<T...>;
template<class A> concept Bare=requires{A::flag;};
template<class A> concept Both=A::flag && A::template flag<int>;
struct ScalarTrue {static constexpr bool flag=true;};
struct ScalarFalse {static constexpr bool flag=false;};
struct Pack {template<class... T> static constexpr bool flag=sizeof...(T)==1;};
struct Missing {};
template<class A> requires Simple<A,int> constexpr int f(){return 1;}
template<class A> constexpr int f(){return 2;}
"""
BODY="""
static_assert(Simple<ScalarTrue,int>);
static_assert(!Simple<ScalarFalse,int>);
static_assert(Simple<Pack,int>);
static_assert(!Simple<Pack,int,long>);
static_assert(!Simple<Pack>);
static_assert(!Simple<Missing,int>);
static_assert(Bare<ScalarTrue> && !Bare<Pack> && !Bare<Missing>);
static_assert(!Both<ScalarTrue> && !Both<Pack>);
static_assert(f<ScalarTrue>()==1 && f<Pack>()==1 && f<Missing>()==2);
extern "C" int exercise(){return f<ScalarTrue>()+f<Pack>()+f<ScalarFalse>()+f<Missing>();}
"""
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--compiler',required=True,type=Path)
    p.add_argument('--elf-host-linker',required=True,type=Path)
    a=p.parse_args()
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux','-std=c++20']
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'constraint.cpp'
        src.write_text(CLASSES+BODY,encoding='ascii')
        obj=d/'constraint.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise();\nint main(){return exercise()==6?0:1;}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,source in [('ordinary','bool bad(){return Pack::flag;}'),
                            ('nondependent','template<class T> concept Bad=Pack::flag;'),
                            ('nontemplate_requires','constexpr bool bad=requires{Pack::flag;};')]:
            bad=d/(name+'.cpp')
            bad.write_text(CLASSES+source+'\n',encoding='ascii')
            r=subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], str(bad)],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and 'variable template named without template arguments' in r.stderr,(name,r.stderr)
        print('DEPENDENT_VARIABLE_TEMPLATE_CONSTRAINT_PASS')
if __name__=='__main__':
    main()
