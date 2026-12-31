// SPDX-License-Identifier: Apache-2.0
#include <cx/native_thread_control_abi.hpp>
extern "C" unsigned char __cppgm_tls_template_start[],__cppgm_tls_template_end[];
extern "C" unsigned char __cppgm_tls_block_start[],__cppgm_tls_thread_pointer[];
extern "C" unsigned char __cppgm_tls_template_alignment[];
extern "C" void __cppgm_finish_thread() noexcept;
extern "C" int __cxa_thread_atexit(void (*)(void*),void*,void*) noexcept;
using Control=cx::native::thread_abi::Control;
static thread_local constinit int marker=17;
static thread_local constinit int zero=0;
static int order=0;
static int one=1,two=2,three=3;
static void append(void* raw) {
    int n=*static_cast<int*>(raw);
    order=order*10+n;
    if(n==2 && __cxa_thread_atexit(append,&three,nullptr)!=0) order=-1;
}
struct Base { virtual ~Base() {} };
struct Derived : Base { int v=42; };
static bool exercise() {
    Derived d;
    Base* b=&d;
    if(!dynamic_cast<Derived*>(b) || dynamic_cast<Derived*>(b)->v!=42) return false;
    try {
        try { throw 17; }
        catch (int x) { if(x!=17)return false; throw; }
    } catch(int x) { if(x!=17)return false; }
    return true;
}
int main() {
    auto t=reinterpret_cast<unsigned long>(__cppgm_tls_thread_pointer);
    auto b=reinterpret_cast<unsigned long>(__cppgm_tls_block_start);
    auto a=reinterpret_cast<unsigned long>(__cppgm_tls_template_alignment);
    auto f=reinterpret_cast<unsigned long>(__cppgm_tls_template_end)-
           reinterpret_cast<unsigned long>(__cppgm_tls_template_start);
    Control* tp;
    asm("mov %%fs:0,%0" : "=r"(tp));
    if(sizeof(Control)!=32||a<16||(a&(a-1))||t<=b||((t-b)%a)||
       f>t-b||t%a||reinterpret_cast<unsigned long>(tp)!=t||
       tp->self!=tp||tp->storage||tp->floor||!tp->ceiling) return 1;
    if(marker!=17||zero!=0)return 2;
    marker=42;zero=7;
    if(!exercise()||marker!=42||zero!=7)return 3;
    if(__cxa_thread_atexit(append,&one,nullptr)||__cxa_thread_atexit(append,&two,nullptr))return 4;
    __cppgm_finish_thread();
    if(order!=231)return 5;
    __cppgm_finish_thread();
    if(order!=231)return 6;
    return 42;
}
