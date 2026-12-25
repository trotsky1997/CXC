# SPDX-License-Identifier: Apache-2.0
"""Actual packaged C++23 SDK unordered_map const find and collision instrumentation."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <unordered_map>
#include <string>
#include <type_traits>
#include <utility>
using M=std::unordered_map<std::string,int>;
static_assert(std::is_same_v<M::mapped_type,int>);
static_assert(std::is_same_v<M::key_type,std::string>);
static_assert(std::is_same_v<decltype(std::declval<const M&>().find(std::declval<const std::string&>())),M::const_iterator>);
struct Trace{int hashes=0;int comparisons=0;int matches=0;};
struct Hash{
    Trace* t;
    std::size_t operator()(const std::string&)const noexcept{++t->hashes;return 0;}
};
struct Equal{
    Trace* t;
    bool operator()(const std::string& a,const std::string& b)const noexcept{
        ++t->comparisons;
        bool same=a==b;
        if(same)++t->matches;
        return same;
    }
};
using Map=std::unordered_map<std::string,int,Hash,Equal>;
bool probe(int n){
    Trace t;
    Map m(8,Hash{&t},Equal{&t});
    m["a"]=n;m["b"]=n+1;m["c"]=n+2;
    int* original=&m.at("b");
    const Map& c=m;
    t=Trace{};
    auto hit=c.find("b");
    if(hit==c.end() || hit->second!=n+1 || &hit->second!=original ||
       t.hashes<1 || t.comparisons<1 || t.matches!=1)return false;
    t=Trace{};
    auto miss=c.find("z");
    if(miss!=c.end() || t.hashes<1 || t.comparisons!=3 || t.matches!=0 || c.size()!=3)return false;
    t=Trace{};
    const auto& value=c.at("b");
    return value==n+1 && &value==original && t.matches==1 && c.size()==3;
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
    if not (a.cxx_include/'unordered_map').is_file() or not (a.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <unordered_map> and target c++config.h required')
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-std=c++20','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
             '-I'+str(a.target_include.resolve()),*('-I'+str(x.resolve()) for x in a.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'unordered.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'unordered.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-L'+str(a.sdk_lib.resolve()),'-Wl,-rpath,'+str(a.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        bad=d/'bad.cpp'
        bad.write_text(PREFIX+'void bad(const Map& m){m.find("b")->second=4;}\n',encoding='ascii')
        r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
        assert r.returncode!=0 and ('const' in r.stderr or 'modifiable' in r.stderr),r.stderr
        print('NATIVE_SDK_UNORDERED_CONST_FIND_PROBE_PASS')
if __name__=='__main__':
    main()
