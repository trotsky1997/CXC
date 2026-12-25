# SPDX-License-Identifier: Apache-2.0
"""Actual SDK initializer_list CTAD through copy deduction candidate."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX = """
#include <initializer_list>
#include <type_traits>
struct User {
    int n;
};
template<class T> struct Box {
    int n;
    constexpr Box(std::initializer_list<T> a):n(static_cast<int>(a.size())){}
};
constexpr bool control(){
    Box b{1,2};
    return std::is_same_v<decltype(b),Box<int>> && b.n==2;
}
static_assert(control());
"""
POSITIVE = """
template<class T,class... U> constexpr bool packed(U... values){
    auto list=std::initializer_list{static_cast<T>(values)...};
    static_assert(std::is_same_v<decltype(list),std::initializer_list<T>>);
    return list.size()==sizeof...(U) && *list.begin()==3;
}
constexpr bool check(int n){
    std::initializer_list direct{n,n+1};
    std::initializer_list copy={n+2,n+3};
    static_assert(std::is_same_v<decltype(direct),std::initializer_list<int>>);
    return direct.size()==2 && *direct.begin()==n && copy.size()==2 && *copy.begin()==n+2
        && packed<int>(3,4) && std::initializer_list{n}.size()==1;
}
static_assert(check(7));
extern "C" int exercise(int n){return check(n)?0:1;}
"""

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--compiler',required=True,type=Path)
    p.add_argument('--elf-host-linker',required=True,type=Path)
    p.add_argument('--cxx-include',required=True,type=Path)
    p.add_argument('--target-include',required=True,type=Path)
    p.add_argument('--include',action='append',default=[],type=Path)
    a=p.parse_args()
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-std=c++23','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
             '-I'+str(a.target_include.resolve()),*('-I'+str(x.resolve()) for x in a.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        for name,body,good in [('user_control',PREFIX,True),('standard_direct',PREFIX+POSITIVE,True),
            ('mixed',PREFIX+'void bad(){std::initializer_list a{1,2L};}',False),
            ('empty',PREFIX+'void bad(){std::initializer_list a{};}',False)]:
            src=d/(name+'.cpp');obj=d/(name+'.o');src.write_text(body,encoding='ascii')
            r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=60)
            print(name,r.returncode,r.stderr,flush=True)
            if good:
                assert r.returncode==0,(name,r.stderr)
                if name=='standard_direct':
                    h=d/'host.cpp'
                    h.write_text('extern "C" int exercise(int);int main(){return exercise(17)||exercise(-5);}',encoding='ascii')
                    exe=d/'test'
                    subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
                    subprocess.run([str(exe)],check=True,timeout=20)
            else:
                assert r.returncode!=0 and 'deduction' in r.stderr,(name,r.stderr)
        print('NATIVE_SDK_INITIALIZER_LIST_CTAD_PASS')

if __name__=='__main__':
    main()
