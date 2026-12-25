# SPDX-License-Identifier: Apache-2.0
"""Actual packaged C++23 SDK coroutine suspension, cancellation and frame destruction instrumentation."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <coroutine>
#ifndef __cpp_lib_coroutine
#error actual SDK coroutine feature missing
#endif
struct Trace {
    int count=0;
    int events[8]={};
    int live=0;
    void record(int n){if(count<8)events[count]=n;++count;}
};
struct Task {
    struct promise_type;
    using Handle=std::coroutine_handle<promise_type>;
    Handle handle;
    struct promise_type {
        Trace& t;
        int value=0;
        promise_type(Trace& trace,int):t(trace){t.record(1);}
        ~promise_type(){t.record(8);}
        Task get_return_object() noexcept {return {Handle::from_promise(*this)};}
        std::suspend_always initial_suspend() noexcept {t.record(2);return {};}
        std::suspend_always final_suspend() noexcept {t.record(7);return {};}
        std::suspend_always yield_value(int n) noexcept {value=n;t.record(4);return {};}
        void return_value(int n) noexcept {value=n;t.record(5);}
        void unhandled_exception() noexcept {value=-999;}
    };
};
struct Guard {
    Trace& t;
    explicit Guard(Trace& trace):t(trace){++t.live;t.record(3);}
    ~Guard(){--t.live;t.record(6);}
};
Task produce(Trace& t,int n){
    Guard guard(t);
    co_yield n;
    co_return n+1;
}
bool probe(int n,bool cancel){
    Trace t;
    Task task=produce(t,n);
    if(!task.handle || task.handle.done() || t.live!=0 || t.count!=2 ||
       t.events[0]!=1 || t.events[1]!=2)return false;
    task.handle.resume();
    if(task.handle.done() || t.live!=1 || t.count!=4 ||
       t.events[2]!=3 || t.events[3]!=4 || task.handle.promise().value!=n)return false;
    if(cancel){
        task.handle.destroy();
        return t.live==0 && t.count==6 && t.events[4]==6 && t.events[5]==8;
    }
    task.handle.resume();
    if(!task.handle.done() || t.live!=0 || t.count!=7 ||
       task.handle.promise().value!=n+1 || t.events[4]!=5 || t.events[5]!=6 ||
       t.events[6]!=7)return false;
    task.handle.destroy();
    return t.count==8 && t.events[7]==8 && t.live==0;
}
"""
BODY="""
extern "C" int exercise(int n){return probe(n,true)&&probe(n,false)?0:1;}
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
    if not (a.cxx_include/'coroutine').is_file() or not (a.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <coroutine> and target c++config.h required')
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-std=c++20','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
             '-I'+str(a.target_include.resolve()),*('-I'+str(x.resolve()) for x in a.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'coroutine.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'coroutine.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-L'+str(a.sdk_lib.resolve()),'-Wl,-rpath,'+str(a.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        bad=d/'bad.cpp'
        bad.write_text(PREFIX+"""
struct InvalidAwaiter {
    bool await_ready() const noexcept;
    int await_suspend(std::coroutine_handle<>) const noexcept;
    void await_resume() const noexcept;
};
Task invalid(Trace& t,int n){ co_await InvalidAwaiter{}; co_return 7; }
""",encoding='ascii')
        r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
        assert r.returncode!=0 and 'await_suspend' in r.stderr,r.stderr
        print('NATIVE_SDK_COROUTINE_PROBE_PASS')
if __name__=='__main__':
    main()
