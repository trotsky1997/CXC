# SPDX-License-Identifier: Apache-2.0
"""Actual packaged C++23 SDK allocator_traits allocate_at_least."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <memory>
#if !defined(__cpp_lib_allocate_at_least) || __cpp_lib_allocate_at_least < 202302L
#error actual allocate_at_least SDK feature not enabled
#endif
struct Fallback {
    using value_type=int;
    constexpr int* allocate(std::size_t n){return std::allocator<int>{}.allocate(n);}
    constexpr void deallocate(int* p,std::size_t n){std::allocator<int>{}.deallocate(p,n);}
};
constexpr bool probe(int n){
    std::allocator<int> a;
    auto r=std::allocator_traits<std::allocator<int>>::allocate_at_least(a,2);
    bool ok=r.ptr!=nullptr && r.count>=2;
    if(ok){
        std::construct_at(r.ptr,n);
        std::construct_at(r.ptr+1,n+1);
        ok=*r.ptr==n && r.ptr[1]==n+1;
        std::destroy_at(r.ptr+1);
        std::destroy_at(r.ptr);
    }
    a.deallocate(r.ptr,r.count);
    Fallback f;
    auto s=std::allocator_traits<Fallback>::allocate_at_least(f,3);
    ok=ok && s.ptr!=nullptr && s.count==3;
    f.deallocate(s.ptr,s.count);
    return ok;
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
        src=d/'allocate_at_least.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'allocate_at_least.o'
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
        print('NATIVE_SDK_ALLOCATE_AT_LEAST_PASS')
if __name__=='__main__':
    main()
