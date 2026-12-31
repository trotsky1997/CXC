// SPDX-License-Identifier: Apache-2.0
#if defined(CX_ALLOCATION_SOURCE_PROBE)
#include "../../../../sdk/runtime/include/cx/native_exception_base.hpp"
#else
#include <cx/native_exception_base.hpp>
#endif
#include <cstddef>

void* operator new(std::size_t);
void* operator new[](std::size_t);
void operator delete(void*) noexcept;
void operator delete[](void*) noexcept;
void operator delete(void*,std::size_t) noexcept;
void operator delete[](void*,std::size_t) noexcept;
extern "C" void* cppgm_builtin_operator_new(std::size_t);
extern "C" void* cppgm_builtin_operator_new_array(std::size_t);
extern "C" void cppgm_builtin_operator_delete(void*) noexcept;
extern "C" void cppgm_builtin_operator_delete_array(void*) noexcept;
extern "C" [[noreturn]] void __cxa_throw_bad_array_new_length();

bool text_equal(const char* a,const char* b) {
    while(*a && *a==*b) {++a;++b;}
    return *a==*b;
}
bool aligned(void* pointer) {
    return pointer && reinterpret_cast<std::size_t>(pointer)%16==0;
}
int main() {
    // Real language new/delete and array construction/destruction.
    int* value=new int(42);
    if(*value!=42 || !aligned(value)) return 1;
    delete value;
    unsigned char* array=new unsigned char[3]{1,2,3};
    if(array[0]!=1 || array[2]!=3) return 2;
    delete[] array;
    // All matching aliases must use one physical heap family, including
    // sized deallocation. Actual live payload write/read before release.
    void* a=cppgm_builtin_operator_new(16);
    if(!aligned(a)) return 3;
    static_cast<unsigned char*>(a)[0]=17;
    if(static_cast<unsigned char*>(a)[0]!=17) return 4;
    ::operator delete(a,16);
    void* b=::operator new(24);
    if(!aligned(b)) return 5;
    cppgm_builtin_operator_delete(b);
    void* c=cppgm_builtin_operator_new_array(8);
    if(!aligned(c)) return 6;
    ::operator delete[](c,8);
    void* d=::operator new[](8);
    if(!aligned(d)) return 7;
    cppgm_builtin_operator_delete_array(d);
    void* e=::operator new(0);
    if(!aligned(e)) return 8;
    ::operator delete(e);
    void* f=cppgm_builtin_operator_new(1);
    if(!aligned(f)) return 9;
    ::operator delete(f);
    void* g=cppgm_builtin_operator_new_array(1);
    if(!aligned(g)) return 10;
    ::operator delete[](g);
    cppgm_builtin_operator_delete(nullptr);
    cppgm_builtin_operator_delete_array(nullptr);

    // Deterministic impossible allocation rejected before actual malloc;
    // never try to exhaust physical memory or execute an invalid pointer.
    const std::size_t impossible=static_cast<std::size_t>(-1);
    bool caught=false;
    try { void* p=::operator new(impossible);::operator delete(p);return 11; }
    catch (const std::bad_alloc& reason) { caught=text_equal(reason.what(),"std::bad_alloc"); }
    if(!caught) return 12;
    caught=false;
    try { void* p=cppgm_builtin_operator_new(impossible);cppgm_builtin_operator_delete(p);return 13; }
    catch (const std::exception& reason) { caught=text_equal(reason.what(),"std::bad_alloc"); }
    if(!caught) return 14;
    caught=false;
    try { void* p=::operator new[](impossible);::operator delete[](p);return 15; }
    catch (const std::bad_alloc& reason) { caught=text_equal(reason.what(),"std::bad_alloc"); }
    if(!caught) return 16;
    caught=false;
    try { void* p=cppgm_builtin_operator_new_array(impossible);cppgm_builtin_operator_delete_array(p);return 17; }
    catch (const std::exception& reason) { caught=text_equal(reason.what(),"std::bad_alloc"); }
    if(!caught) return 18;

    // Runtime array-new invalid extent must use the real length exception.
    int invalid=-1;
    caught=false;
    try { int* p=new int[invalid];delete[] p;return 19; }
    catch (const std::bad_array_new_length& reason) {
        caught=text_equal(reason.what(),"std::bad_array_new_length");
    }
    if(!caught) return 20;
    caught=false;
    try { __cxa_throw_bad_array_new_length(); }
    catch (const std::bad_alloc& reason) { caught=text_equal(reason.what(),"std::bad_array_new_length"); }
    if(!caught) return 21;
    // Actual state after exception unwinding, no poisoned allocator.
    int* restored=new int(42);
    if(*restored!=42) return 22;
    delete restored;
    return 42;
}
