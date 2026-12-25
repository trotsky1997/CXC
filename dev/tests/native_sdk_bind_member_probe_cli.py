# SPDX-License-Identifier: Apache-2.0
"""Actual packaged SDK C++23 bind member-pointer invocable and reference forwarding instrumentation."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <functional>
#include <type_traits>
#include <utility>
struct Trace{int calls=0;int ids[2]={};int left[2]={};int right[2]={};};
struct Sink{
    int id;
    int data;
    Trace* t;
    constexpr int add(int a,int b){
        if(t->calls<2){t->ids[t->calls]=id;t->left[t->calls]=a;t->right[t->calls]=b;}
        ++t->calls;
        data+=10*a+b;
        return data;
    }
};
using Method=int(Sink::*)(int,int);
static_assert(std::is_invocable_v<Method,Sink*&,int,int>);
static_assert(std::is_invocable_v<Method const,Sink*&,int,int>);
static_assert(!std::is_invocable_v<Method,const Sink*,int,int>);
static_assert(std::is_invocable_r_v<int&,int Sink::*,Sink*>);
static_assert(std::is_invocable_r_v<const int&,int Sink::*,const Sink*>);
constexpr bool check(int n){
    Trace t;
    Sink a{1,n,&t}, b{2,n+1,&t};
    Sink* p=&a;
    auto run=std::bind(&Sink::add,std::ref(p),std::placeholders::_2,std::placeholders::_1);
    auto data=std::bind(&Sink::data,std::ref(p));
    static_assert(std::is_same_v<decltype(data()),int&>);
    static_assert(std::is_invocable_v<decltype(run)&,int,int>);
    if(t.calls!=0 || &data()!=&a.data)return false;
    if(run(3,2)!=n+23 || a.data!=n+23 || b.data!=n+1)return false;
    p=&b;
    if(&data()!=&b.data || run(5,4)!=n+46 || b.data!=n+46)return false;
    data()=n+8;
    return b.data==n+8 && a.data==n+23 && t.calls==2 &&
        t.ids[0]==1 && t.left[0]==2 && t.right[0]==3 &&
        t.ids[1]==2 && t.left[1]==4 && t.right[1]==5;
}
static_assert(check(7));
"""
BODY="""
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
    if not (a.cxx_include/'functional').is_file() or not (a.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <functional> and target c++config.h required')
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-std=c++20','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
             '-I'+str(a.target_include.resolve()),*('-I'+str(x.resolve()) for x in a.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'bind.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'bind.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        bad=d/'bad.cpp'
        bad.write_text(PREFIX+"void bad(const Sink& s){auto f=std::bind(&Sink::add,&s,1,2);(void)f();}\n",encoding='ascii')
        r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
        assert r.returncode!=0 and ('no viable' in r.stderr or 'no matching' in r.stderr or 'no type named' in r.stderr),r.stderr
        print('NATIVE_SDK_BIND_MEMBER_PROBE_PASS')
if __name__=='__main__':
    main()
