# SPDX-License-Identifier: Apache-2.0
"""Actual packaged C++23 SDK find_last predicate and projection instrumentation."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <algorithm>
#include <ranges>
#include <forward_list>
#if !defined(__cpp_lib_ranges_find_last) || __cpp_lib_ranges_find_last < 202207L
#error actual ranges find_last SDK feature not enabled
#endif
struct Item{int key;int id;};
struct Trace{int projection=0,predicate=0;int ids[5]={};int keys[5]={};};
struct Project{
    Trace* t;
    constexpr int operator()(const Item& x)const{
        if(t->projection<5)t->ids[t->projection]=x.id;
        ++t->projection;return x.key;
    }
};
struct IsEven{
    Trace* t;
    constexpr bool operator()(int x)const{
        if(t->predicate<5)t->keys[t->predicate]=x;
        ++t->predicate;return x%2==0;
    }
};
struct Bad{void operator()()const{}};
template<class F> concept CanFind=requires(int(&a)[3],F f){std::ranges::find_last_if(a,f);};
static_assert(CanFind<IsEven> && !CanFind<Bad>);
constexpr bool control(){
    Item a[5]={{2,0},{3,1},{4,2},{5,3},{7,4}};
    Trace t;
    auto r=std::ranges::find_last_if(a,IsEven{&t},Project{&t});
    return r.begin()==a+2 && r.end()==a+5 && t.predicate<=5 && t.projection<=5 && t.predicate>0 && t.projection>0;
}
static_assert(control());
"""
BODY="""
extern "C" int exercise(int n){
    std::forward_list<Item> f={{2,n},{3,n+1},{4,n+2},{5,n+3},{7,n+4}};
    Trace t;
    auto r=std::ranges::find_last_if(f,IsEven{&t},Project{&t});
    if(r.empty() || r.begin()->id!=n+2 || r.end()!=f.end() || t.projection!=5 || t.predicate!=5)return 1;
    int keys[5]={2,3,4,5,7};
    for(int i=0;i<5;++i)if(t.ids[i]!=n+i || t.keys[i]!=keys[i])return 2;
    t=Trace{};
    auto z=std::ranges::find_last_if(f.begin(),f.begin(),IsEven{&t},Project{&t});
    return z.empty() && t.predicate==0 && t.projection==0?0:3;
}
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
    if not (a.cxx_include/'algorithm').is_file() or not (a.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <algorithm> and target c++config.h required')
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-std=c++23','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
             '-I'+str(a.target_include.resolve()),*('-I'+str(x.resolve()) for x in a.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'ranges_find_last_probe.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'ranges_find_last_probe.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-L'+str(a.sdk_lib.resolve()),'-Wl,-rpath,'+str(a.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,op in [('bad_callable','std::ranges::find_last_if(a,Bad{})')]:
            bad=d/(name+'.cpp')
            bad.write_text(PREFIX+'void bad(){int a[2]={1,2};(void)'+op+';}\n',encoding='ascii')
            r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and ('no viable function for the call' in r.stderr or 'no matching constructor' in r.stderr),(name,r.stderr)
        print('NATIVE_SDK_RANGES_FIND_LAST_PROBE_PASS')
if __name__=='__main__':
    main()
