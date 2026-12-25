# SPDX-License-Identifier: Apache-2.0
"""Actual packaged C++23 SDK allocator construct_at/destroy_at lifetime instrumentation."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <memory>
#include <type_traits>
struct Trace{int live=0;int count=0;int kind[4]={};int value[4]={};};
struct Item{
    Trace* t;
    int n;
    constexpr Item(Trace* tt,int nn):t(tt),n(nn){++t->live;record(1);}
    Item(const Item&)=delete;
    constexpr ~Item(){record(2);--t->live;}
    constexpr void record(int k){
        if(t->count<4){t->kind[t->count]=k;t->value[t->count]=n;}
        ++t->count;
    }
};
constexpr bool probe(int n){
    Trace t;
    std::allocator<Item> allocator;
    Item* p=allocator.allocate(2);
    bool ok=t.count==0 && t.live==0;
    Item* first=std::construct_at(p,&t,n);
    Item* second=std::construct_at(p+1,&t,n+1);
    ok=ok && first==p && second==p+1 && t.live==2 &&
       t.count==2 && p[0].n==n && p[1].n==n+1;
    std::destroy_at(second);
    ok=ok && t.live==1 && t.count==3 && first->n==n;
    std::destroy_at(first);
    allocator.deallocate(p,2);
    return ok && t.live==0 && t.count==4 && t.kind[0]==1 && t.kind[1]==1 &&
        t.kind[2]==2 && t.kind[3]==2 && t.value[0]==n && t.value[1]==n+1 &&
        t.value[2]==n+1 && t.value[3]==n;
}
static_assert(probe(7));
"""
BODY="""
extern "C" int exercise(int n){return probe(n)?0:1;}
"""
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--compiler',required=True,type=Path)
    p.add_argument('--elf-host-linker',required=True,type=Path)
    p.add_argument('--cxx-include',required=True,type=Path)
    p.add_argument('--target-include',required=True,type=Path)
    p.add_argument('--include',action='append',default=[],type=Path)
    p.add_argument('--sdk-lib',required=True,type=Path)
    a=p.parse_args()
    if not (a.sdk_lib/'libstdc++.so').is_file():
        p.error('actual SDK libstdc++.so required')
    if not (a.cxx_include/'memory').is_file() or not (a.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <memory> and target c++config.h required')
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-std=c++20','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
             '-I'+str(a.target_include.resolve()),*('-I'+str(x.resolve()) for x in a.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'allocator.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'allocator.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-L'+str(a.sdk_lib.resolve()),'-Wl,-rpath,'+str(a.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        bad=d/'bad.cpp'
        bad.write_text(PREFIX+"""
constexpr int leak(){
    std::allocator<int> a;
    int* p=a.allocate(1);
    std::construct_at(p,3);
    return *p;
}
static_assert(leak()==3);
""",encoding='ascii')
        r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
        assert r.returncode!=0 and ('constant expression' in r.stderr or 'constant evaluation' in r.stderr or 'static assertion' in r.stderr),r.stderr
        print('NATIVE_SDK_ALLOCATOR_LIFETIME_PROBE_PASS')
if __name__=='__main__':
    main()
