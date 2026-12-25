# SPDX-License-Identifier: Apache-2.0
"""Actual packaged C++23 SDK allocator_traits allocate_at_least dispatch instrumentation."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <memory>
#if !defined(__cpp_lib_allocate_at_least) || __cpp_lib_allocate_at_least < 202302L
#error actual allocate_at_least SDK feature not enabled
#endif
struct Trace{
    int direct=0,at_least=0,releases=0;
    std::size_t requested=0,allocated=0,released=0;
};
struct Fallback{
    using value_type=int;
    Trace* t;
    constexpr int* allocate(std::size_t n){
        ++t->direct;t->requested=n;t->allocated=n;
        return std::allocator<int>{}.allocate(n);
    }
    constexpr void deallocate(int* p,std::size_t n){
        ++t->releases;t->released=n;
        std::allocator<int>{}.deallocate(p,n);
    }
};
struct Custom{
    using value_type=int;
    Trace* t;
    constexpr int* allocate(std::size_t n){
        ++t->direct;t->requested=n;t->allocated=n;
        return std::allocator<int>{}.allocate(n);
    }
    constexpr std::allocation_result<int*> allocate_at_least(std::size_t n){
        ++t->at_least;t->requested=n;t->allocated=n+2;
        return {std::allocator<int>{}.allocate(n+2),n+2};
    }
    constexpr void deallocate(int* p,std::size_t n){
        ++t->releases;t->released=n;
        std::allocator<int>{}.deallocate(p,n);
    }
};
constexpr bool probe(int n){
    Trace t;
    Custom a{&t};
    auto r=std::allocator_traits<Custom>::allocate_at_least(a,2);
    bool ok=r.count==4 && t.direct==0 && t.at_least==1 && t.requested==2 && t.allocated==4 && r.ptr!=nullptr;
    if(ok){
        std::construct_at(r.ptr+3,n);
        ok=r.ptr[3]==n;
        std::destroy_at(r.ptr+3);
    }
    std::allocator_traits<Custom>::deallocate(a,r.ptr,r.count);
    if(!ok || t.releases!=1 || t.released!=4)return false;
    Trace f;
    Fallback b{&f};
    auto s=std::allocator_traits<Fallback>::allocate_at_least(b,3);
    ok=s.count==3 && f.direct==1 && f.at_least==0 && f.requested==3 && f.allocated==3;
    std::allocator_traits<Fallback>::deallocate(b,s.ptr,s.count);
    return ok && f.releases==1 && f.released==3;
}
static_assert(probe(13));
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
             '-std=c++23','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
             '-I'+str(a.target_include.resolve()),*('-I'+str(x.resolve()) for x in a.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'allocate_at_least_probe.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'allocate_at_least_probe.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-L'+str(a.sdk_lib.resolve()),'-Wl,-rpath,'+str(a.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,op in [('void_allocator','void bad(){std::allocator<void> a;std::allocator_traits<std::allocator<void>>::allocate_at_least(a,1);}')]:
            bad=d/(name+'.cpp')
            bad.write_text(PREFIX+op+'\n',encoding='ascii')
            r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and ('deleted' in r.stderr or 'no viable' in r.stderr),(name,r.stderr)
        print('NATIVE_SDK_ALLOCATE_AT_LEAST_PROBE_PASS')
if __name__=='__main__':
    main()
