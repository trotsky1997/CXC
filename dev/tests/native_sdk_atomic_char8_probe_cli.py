# SPDX-License-Identifier: Apache-2.0
"""Actual packaged SDK C++23 atomic char8_t and RMW state instrumentation."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <atomic>
#include <type_traits>
using A=std::atomic<char8_t>;
static_assert(A::is_always_lock_free==(ATOMIC_CHAR_LOCK_FREE==2));
static_assert(!std::is_copy_constructible_v<A>);
static_assert(std::is_same_v<decltype(std::declval<A&>().load()),char8_t>);
struct Trace {
    char8_t prior[5]={};
    char8_t after[5]={};
    bool cas[2]={};
};
bool check(int n){
    char8_t initial=n>0 ? u8'a':u8'k';
    A x(initial);
    Trace t;
    t.prior[0]=x.exchange(u8'b');
    t.after[0]=x.load();
    char8_t expected=u8'z';
    t.cas[0]=x.compare_exchange_strong(expected,u8'c',std::memory_order_acq_rel,std::memory_order_acquire);
    t.prior[1]=expected;
    t.after[1]=x.load();
    t.cas[1]=x.compare_exchange_strong(expected,u8'c',std::memory_order_acq_rel,std::memory_order_acquire);
    t.prior[2]=expected;
    t.after[2]=x.load();
    t.prior[3]=x.fetch_add(1,std::memory_order_relaxed);
    t.after[3]=x.load();
    t.prior[4]=x.fetch_sub(2,std::memory_order_relaxed);
    t.after[4]=x.load();
    char8_t before[5]={initial,u8'b',u8'b',u8'c',u8'd'};
    char8_t after[5]={u8'b',u8'b',u8'c',u8'd',u8'b'};
    for(int i=0;i<5;++i)if(t.prior[i]!=before[i] || t.after[i]!=after[i])return false;
    if(t.cas[0] || !t.cas[1])return false;
    x.store(initial,std::memory_order_release);
    return x.load(std::memory_order_acquire)==initial;
}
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
    if not (a.cxx_include/'atomic').is_file() or not (a.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <atomic> and target c++config.h required')
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-std=c++20','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
             '-I'+str(a.target_include.resolve()),*('-I'+str(x.resolve()) for x in a.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'atomic.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'atomic.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        bad=d/'bad.cpp'
        bad.write_text(PREFIX+"void bad(){A a(u8'a');A b(a); (void)b;}\n",encoding='ascii')
        r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
        assert r.returncode!=0 and ('deleted' in r.stderr or 'no matching' in r.stderr),r.stderr
        print('NATIVE_SDK_ATOMIC_CHAR8_PROBE_PASS')
if __name__=='__main__':
    main()
