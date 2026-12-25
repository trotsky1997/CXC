# SPDX-License-Identifier: Apache-2.0
"""Actual packaged C++23 SDK shift algorithms move-assignment instrumentation."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <algorithm>
#if !defined(__cpp_lib_shift) || __cpp_lib_shift < 202202L
#error actual ranges shift SDK feature not enabled
#endif

struct Trace{int count=0;int from[3]={};int into[3]={};};
struct Item {
    Trace* trace;
    int slot;
    int value;
    constexpr Item(Trace* t,int s,int v):trace(t),slot(s),value(v){}
    Item(const Item&)=delete;
    Item& operator=(const Item&)=delete;
    constexpr Item(Item&& other):trace(other.trace),slot(other.slot),value(other.value){other.value=-999;}
    constexpr Item& operator=(Item&& other){
        if(trace->count<3){trace->from[trace->count]=other.slot;trace->into[trace->count]=slot;}
        ++trace->count;
        value=other.value;other.value=-999;return *this;
    }
};
template<class R> concept CanShift=requires(R& r){std::ranges::shift_left(r,1);std::ranges::shift_right(r,1);};
static_assert(CanShift<Item[4]>);
static_assert(!CanShift<const Item[4]>);
constexpr bool check(int d){
    Trace tl;
    Item a[4]={{&tl,0,d},{&tl,1,d+1},{&tl,2,d+2},{&tl,3,d+3}};
    auto l=std::ranges::shift_left(a,1);
    if(l.begin()!=a || l.end()!=a+3 || tl.count!=3)return false;
    for(int i=0;i<3;++i){
        if(a[i].value!=d+i+1 || tl.from[i]!=i+1 || tl.into[i]!=i)return false;
    }
    Trace tr;
    Item b[4]={{&tr,0,d},{&tr,1,d+1},{&tr,2,d+2},{&tr,3,d+3}};
    auto r=std::ranges::shift_right(b,b+4,1);
    if(r.begin()!=b+1 || r.end()!=b+4 || tr.count!=3)return false;
    for(int i=0;i<3;++i){
        if(b[i+1].value!=d+i || tr.from[i]!=2-i || tr.into[i]!=3-i)return false;
    }
    Trace tz;
    Item c[2]={{&tz,0,d},{&tz,1,d+1}};
    auto z=std::ranges::shift_left(c,0);
    auto e=std::ranges::shift_right(c,2);
    return z.begin()==c && z.end()==c+2 && e.empty() && tz.count==0;
}
static_assert(check(4));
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
        src=d/'ranges_shift.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'ranges_shift.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-L'+str(a.sdk_lib.resolve()),'-Wl,-rpath,'+str(a.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,op in [('const_left','std::ranges::shift_left(a,1)'),('const_right','std::ranges::shift_right(a,1)')]:
            bad=d/(name+'.cpp')
            bad.write_text(PREFIX+'void bad(){Trace t;const Item a[2]={{&t,0,1},{&t,1,2}};(void)'+op+';}\n',encoding='ascii')
            r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and ('no viable function for the call' in r.stderr or 'no matching constructor' in r.stderr),(name,r.stderr)
        print('NATIVE_SDK_RANGES_SHIFT_PROBE_PASS')
if __name__=='__main__':
    main()
