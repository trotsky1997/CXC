# SPDX-License-Identifier: Apache-2.0
"""Actual packaged C++23 SDK constexpr vector sort and reserved element lifecycle instrumentation."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <vector>
#include <algorithm>
#if !defined(__cpp_lib_constexpr_vector) || __cpp_lib_constexpr_vector<201907L
#error actual SDK constexpr vector feature missing
#endif
struct Trace{int live=0;int created=0;int moved=0;int destroyed=0;};
struct Item{
    Trace* t;int n;
    constexpr Item(Trace* tt,int nn):t(tt),n(nn){++t->live;++t->created;}
    Item(const Item&)=delete;
    constexpr Item(Item&& x)noexcept:t(x.t),n(x.n){++t->live;++t->moved;}
    constexpr ~Item(){--t->live;++t->destroyed;}
};
constexpr bool probe(int n){
    std::vector<int> data{n+4,n+1,n+3};
    int calls=0;
    bool domain=true;
    std::sort(data.begin(),data.end(),[&](int a,int b){
        ++calls;
        domain=domain && a>=n+1 && a<=n+4 && b>=n+1 && b<=n+4;
        return a<b;
    });
    if(calls==0 || !domain || data[0]!=n+1 || data[1]!=n+3 || data[2]!=n+4)return false;
    data.push_back(data.front()+data.back());
    if(data.size()!=4 || data.back()!=2*n+5)return false;
    Trace t;
    bool ok=true;
    {
        std::vector<Item> owned;
        owned.reserve(3);
        owned.emplace_back(&t,n);
        Item* first=owned.data();
        owned.emplace_back(&t,n+1);
        owned.emplace_back(&t,n+2);
        ok=owned.data()==first && owned.size()==3 && owned.capacity()>=3 &&
           t.live==3 && t.created==3 && t.moved==0 && t.destroyed==0;
        owned.pop_back();
        ok=ok && t.live==2 && t.destroyed==1 && owned.back().n==n+1;
        owned.clear();
        ok=ok && owned.empty() && t.live==0 && t.destroyed==3;
    }
    return ok && t.live==0 && t.destroyed==3 && t.moved==0;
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
    if not (a.cxx_include/'vector').is_file() or not (a.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <vector> and target c++config.h required')
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-std=c++20','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
             '-I'+str(a.target_include.resolve()),*('-I'+str(x.resolve()) for x in a.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'vector.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'vector.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-L'+str(a.sdk_lib.resolve()),'-Wl,-rpath,'+str(a.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        bad=d/'bad.cpp'
        bad.write_text(PREFIX+"""
constexpr int invalid(){
    std::vector<int> v{1,2};
    return v[2];
}
static_assert(invalid()==0);
""",encoding='ascii')
        r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
        assert r.returncode!=0 and ('constant expression' in r.stderr or 'constant evaluation' in r.stderr or 'static assertion' in r.stderr or ('bits/stl_vector.h:' in r.stderr and 'a call of a function that is not constexpr' in r.stderr)),r.stderr
        print('NATIVE_SDK_CONSTEXPR_VECTOR_SORT_PROBE_PASS')
if __name__=='__main__':
    main()
