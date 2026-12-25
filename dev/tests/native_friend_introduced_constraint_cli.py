# SPDX-License-Identifier: Apache-2.0
"""Constrained friend-introduced class template redeclaration after rebasing."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

BODY="""
template<class T> concept C=sizeof(T)>0;
template<class H> struct Host {
private:
    int n=3;
    template<class U> requires C<U> friend struct Target;
};
Host<int> before;
template<class T> requires C<T> struct Target {
    static constexpr int read(const Host<int>& h){return h.n;}
    static constexpr int read_after(const Host<long>& h){return h.n;}
};
Host<long> after;
static_assert(Target<int>::read(Host<int>{})==3);
static_assert(Target<long>::read_after(Host<long>{})==3);
template<class... H> struct PackHost {
private:
    int n=4;
    template<C... Us> requires (C<Us> && ...) && (sizeof...(Us)>0)
    friend struct PackTarget;
};
PackHost<int> pack_before;
template<C... Ts> requires (C<Ts> && ...) && (sizeof...(Ts)>0)
struct PackTarget {
    static constexpr int read(const PackHost<int>& h){return h.n;}
    static constexpr int read_after(const PackHost<long,int>& h){return h.n;}
};
PackHost<long,int> pack_after;
static_assert(PackTarget<int>::read(PackHost<int>{})==4);
static_assert(PackTarget<long,int>::read_after(PackHost<long,int>{})==4);
extern "C" int exercise(){return Target<int>::read(before)+Target<int>::read_after(after)+
    PackTarget<int>::read(pack_before)+PackTarget<int>::read_after(pack_after);}
"""

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--compiler',required=True,type=Path)
    p.add_argument('--elf-host-linker',required=True,type=Path)
    a=p.parse_args()
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux','-std=c++20']
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'friend.cpp'
        src.write_text(BODY,encoding='ascii')
        obj=d/'friend.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise();\nint main(){return exercise()==14?0:1;}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,invalid in [
            ('different','''template<class T>concept C=sizeof(T)>0;
                template<class H>struct Host{template<class U>requires C<U> friend struct Target;};
                Host<int> x; template<class T>requires (sizeof(T)>1) struct Target {};'''),
            ('pack_different','''template<class... H>struct Host{
                template<class... U>requires (sizeof...(U)>0) friend struct Target;};
                Host<int> x; template<class... T>requires (sizeof...(T)>1) struct Target {};''')]:
            bad=d/(name+'.cpp')
            bad.write_text(invalid+'\n',encoding='ascii')
            r=subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], str(bad)],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and 'different associated constraints' in r.stderr,(name,r.stderr)
        print('FRIEND_INTRODUCED_CONSTRAINT_PASS')
if __name__=='__main__':
    main()
