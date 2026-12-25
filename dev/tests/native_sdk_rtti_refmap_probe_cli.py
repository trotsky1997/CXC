# SPDX-License-Identifier: Apache-2.0
"""Actual packaged C++23 SDK reference_wrapper type_info hash/equality instrumentation."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <functional>
#include <typeinfo>
#include <unordered_map>
#include <type_traits>
struct Trace {int hashes=0;int equal=0;int matches=0;};
using Key=std::reference_wrapper<const std::type_info>;
struct Hash{
    Trace* t;
    std::size_t operator()(const std::type_info&)const noexcept{++t->hashes;return 0;}
};
struct Equal {
    Trace* t;
    bool operator()(const std::type_info&a,const std::type_info&b)const noexcept{
        ++t->equal;
        bool match=a==b;
        if(match)++t->matches;
        return match;
    }
};
static_assert(std::is_invocable_r_v<std::size_t,const Hash&,const Key&>);
static_assert(std::is_invocable_r_v<bool,const Equal&,const Key&,const Key&>);
using Map=std::unordered_map<Key,int,Hash,Equal>;
struct B{virtual ~B(){}};
struct D:B{};
struct E:B{};
bool probe(int n){
    Trace t;
    Map m(8,Hash{&t},Equal{&t});
    m.emplace(std::cref(typeid(B)),n);
    m.emplace(std::cref(typeid(D)),n+1);
    const Map& c=m;
    D d;E e;
    B& derived=d;
    B& missing=e;
    t=Trace{};
    auto hit=c.find(std::cref(typeid(derived)));
    if(hit==c.end() || hit->second!=n+1 || !(hit->first.get()==typeid(D)) ||
       t.hashes<1 || t.equal<1 || t.matches!=1)return false;
    t=Trace{};
    if(c.find(std::cref(typeid(missing)))!=c.end() || t.hashes<1 ||
       t.equal!=2 || t.matches!=0 || c.size()!=2)return false;
    auto duplicate=m.emplace(std::cref(typeid(D)),n+20);
    return !duplicate.second && duplicate.first->second==n+1 && m.size()==2;
}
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
    if not (a.cxx_include/'functional').is_file() or not (a.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <functional> and target c++config.h required')
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-std=c++20','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
             '-I'+str(a.target_include.resolve()),*('-I'+str(x.resolve()) for x in a.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'rtti_map.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'rtti_map.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-L'+str(a.sdk_lib.resolve()),'-Wl,-rpath,'+str(a.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        bad=d/'bad.cpp'
        bad.write_text(PREFIX+"void bad(const Map& m){(void)m.find(1);}\n",encoding='ascii')
        r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
        assert r.returncode!=0 and ('no viable' in r.stderr or 'no matching' in r.stderr),r.stderr
        print('NATIVE_SDK_RTTI_REFMAP_PROBE_PASS')
if __name__=='__main__':
    main()
