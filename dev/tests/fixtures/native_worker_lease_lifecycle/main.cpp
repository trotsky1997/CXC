// SPDX-License-Identifier: Apache-2.0
#include <cx/native_worker_lease_abi.hpp>
using cx::native::thread_abi::WorkerLease;
extern "C" int atexit(void(*)());
extern "C" int __cxa_atexit(void(*)(void*),void*,void*);
static int order,late_refused;
static int one=1,two=2,three=3;
static void final_check(){if(order!=231||late_refused!=1)__builtin_trap();}
static void append(void* raw){
    int n=*static_cast<int*>(raw);
    order=order*10+n;
    if(n==2){
        WorkerLease late{};
        if(__cppgm_worker_reserve(&late)!=0 || late.state!=2)__builtin_trap();
        late_refused=1;
        if(__cxa_atexit(append,&three,nullptr))__builtin_trap();
    }
}
int main(){
    WorkerLease a{},b{};
    if(__cppgm_worker_reserve(nullptr)!=0)return 1;
    if(__cppgm_worker_reserve(&a)!=1||a.state!=1)return 2;
    if(__cppgm_worker_reserve(&a)!=0||a.state!=1)return 3;
    if(__cppgm_worker_reserve(&b)!=1||b.state!=1)return 4;
    __cppgm_worker_release(&a);
    if(a.state!=2||b.state!=1||__cppgm_worker_reserve(&a)!=0)return 5;
    __cppgm_worker_release(&b);
    if(b.state!=2)return 6;
    if(atexit(final_check)||__cxa_atexit(append,&one,nullptr)||__cxa_atexit(append,&two,nullptr))return 7;
    return 42;
}
