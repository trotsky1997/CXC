# SPDX-License-Identifier: Apache-2.0
"""Actual packaged C++23 SDK coroutine owned frame parameter and allocation lifetime instrumentation."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <coroutine>
#include <new>
struct Trace {
    int count=0;
    int events[12]={};
    int originals=0,copies=0,promises=0,last=0;
    bool fail=false;
    static Trace* current;
    void record(int k){if(count<12)events[count]=k;++count;}
};
Trace* Trace::current=nullptr;
struct Arg{
    Trace& t;int n;bool frame=false;
    Arg(Trace& tt,int nn):t(tt),n(nn){++t.originals;t.record(1);}
    Arg(const Arg&)=delete;
    Arg(Arg&& x)noexcept:t(x.t),n(x.n),frame(true){++t.copies;t.record(3);}
    ~Arg(){if(frame){--t.copies;t.record(9);}else{--t.originals;t.record(5);}}
};
struct Task{
    struct promise_type;
    using H=std::coroutine_handle<promise_type>;
    H h;
    struct promise_type{
        Arg& arg;
        explicit promise_type(Arg& a)noexcept:arg(a){++a.t.promises;a.t.record(4);}
        ~promise_type(){arg.t.last=arg.n;--arg.t.promises;arg.t.record(8);}
        static void* operator new(std::size_t size,Arg& a)noexcept{
            a.t.record(2);
            if(a.t.fail)return nullptr;
            return ::operator new(size,std::nothrow);
        }
        static void operator delete(void* p,std::size_t)noexcept{
            Trace::current->record(10);
            ::operator delete(p);
        }
        static Task get_return_object_on_allocation_failure()noexcept{
            Trace::current->record(11);
            return {};
        }
        Task get_return_object()noexcept{return {H::from_promise(*this)};}
        std::suspend_always initial_suspend()noexcept{return {};}
        std::suspend_always final_suspend()noexcept{return {};}
        void return_void()noexcept{arg.t.record(7);}
        void unhandled_exception()noexcept{}
    };
};
Task make(Arg a){
    a.t.record(6);
    a.n+=3;
    co_return;
}
bool probe(int n){
    Trace t;
    Trace::current=&t;
    auto good=make(Arg(t,n));
    if(!good.h || good.h.done() || t.originals!=0 || t.copies!=1 || t.promises!=1 ||
       t.count!=5 || !good.h.promise().arg.frame)return false;
    for(int i=0;i<5;++i)if(t.events[i]!=i+1)return false;
    good.h.resume();
    if(!good.h.done() || t.count!=7 || t.events[5]!=6 || t.events[6]!=7 ||
       good.h.promise().arg.n!=n+3)return false;
    good.h.destroy();
    bool ok=t.count==10 && t.events[7]==8 && t.events[8]==9 && t.events[9]==10 &&
       t.copies==0 && t.promises==0 && t.last==n+3;
    t=Trace{};
    auto cancel=make(Arg(t,n+1));
    if(!cancel.h || cancel.h.done())return false;
    cancel.h.destroy();
    ok=ok && t.count==8 && t.events[5]==8 && t.events[6]==9 && t.events[7]==10 &&
       t.copies==0 && t.promises==0 && t.last==n+1;
    t=Trace{};t.fail=true;
    auto fail=make(Arg(t,n+2));
    ok=ok && !fail.h && t.originals==0 && t.copies==0 && t.promises==0 &&
       t.count==4 && t.events[0]==1 && t.events[1]==2 && t.events[2]==11 && t.events[3]==5;
    Trace::current=nullptr;
    return ok;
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
        src=d/'frame.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'frame.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-L'+str(a.sdk_lib.resolve()),'-Wl,-rpath,'+str(a.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        bad=d/'bad.cpp'
        bad.write_text("""
#include <coroutine>
struct Task {struct promise_type {
 Task get_return_object();
 std::suspend_always initial_suspend() noexcept;
 std::suspend_always final_suspend() noexcept;
 void return_void() noexcept;
 void unhandled_exception() noexcept;
};};
struct Invalid {Invalid();Invalid(const Invalid&);Invalid(Invalid&&)=delete;};
Task bad(Invalid x){co_return;}
""",encoding='ascii')
        r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
        assert r.returncode!=0 and ('deleted' in r.stderr or 'move' in r.stderr),r.stderr
        print('NATIVE_SDK_COROUTINE_FRAME_PARAMETER_PROBE_PASS')
if __name__=='__main__':
    main()
