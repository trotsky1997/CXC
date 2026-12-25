# SPDX-License-Identifier: Apache-2.0
"""Actual packaged C++23 SDK coroutine symmetric transfer exact event instrumentation."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <coroutine>
struct Trace{
    int count=0;int events[12]={};int live=0;
    void record(int k){if(count<12)events[count]=k;++count;}
};
struct Guard{
    Trace& t;
    explicit Guard(Trace& tr):t(tr){++t.live;}
    ~Guard(){--t.live;}
};
struct Task{
    struct promise_type;
    using H=std::coroutine_handle<promise_type>;
    H h;
    struct promise_type{
        Task get_return_object()noexcept{return {H::from_promise(*this)};}
        std::suspend_always initial_suspend()noexcept{return {};}
        std::suspend_always final_suspend()noexcept{return {};}
        void return_void()noexcept{}
        void unhandled_exception()noexcept{}
    };
};
struct Transfer{
    Trace& t;int id;std::coroutine_handle<> next;
    bool await_ready()const noexcept{return false;}
    std::coroutine_handle<> await_suspend(std::coroutine_handle<>)const noexcept{
        t.record(20+id);return next;
    }
    void await_resume()const noexcept{t.record(30+id);}
};
Task repeat(Trace& t,int id,int& remaining,std::coroutine_handle<>& next){
    Guard guard(t);
    while(remaining>0){
        --remaining;t.record(10+id);
        co_await Transfer{t,id,next};
    }
    t.record(40+id);
}
bool probe(int n){
    Trace t;
    int remaining=n>0?3:4;
    std::coroutine_handle<> a,b;
    auto first=repeat(t,1,remaining,b);
    auto second=repeat(t,2,remaining,a);
    a=first.h;b=second.h;
    if(t.live!=0 || t.count!=0 || a.done() || b.done())return false;
    a.resume();
    bool ok=remaining==0 && t.live==1;
    if(n>0){
        int expected[9]={11,21,12,22,31,11,21,32,42};
        ok=ok&&!a.done()&&b.done()&&t.count==9;
        for(int i=0;i<9;++i)if(t.events[i]!=expected[i])ok=false;
    }else{
        int expected[12]={11,21,12,22,31,11,21,32,12,22,31,41};
        ok=ok&&a.done()&&!b.done()&&t.count==12;
        for(int i=0;i<12;++i)if(t.events[i]!=expected[i])ok=false;
    }
    a.destroy();b.destroy();
    return ok&&t.live==0;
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
    if not (a.cxx_include/'coroutine').is_file() or not (a.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <coroutine> and target c++config.h required')
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-std=c++20','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
             '-I'+str(a.target_include.resolve()),*('-I'+str(x.resolve()) for x in a.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'transfer.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'transfer.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-L'+str(a.sdk_lib.resolve()),'-Wl,-rpath,'+str(a.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        bad=d/'bad.cpp'
        bad.write_text(PREFIX+"""
struct BadAwaiter {
    bool await_ready()const noexcept;
    bool& await_suspend(std::coroutine_handle<>)const noexcept;
    void await_resume()const noexcept;
};
Task bad(){co_await BadAwaiter{};}
""",encoding='ascii')
        r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
        assert r.returncode!=0 and 'await_suspend' in r.stderr,r.stderr
        print('NATIVE_SDK_COROUTINE_TRANSFER_PROBE_PASS')
if __name__=='__main__':
    main()
