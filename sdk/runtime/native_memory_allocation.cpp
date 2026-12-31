// SPDX-License-Identifier: Apache-2.0
#include "include/cx/native_exception_base.hpp"
#include <cstddef>
#include "include/cx/freestanding_cstdlib.hpp"

// Selected ordinary Native allocation ABI, one provider for the actual
// scalar/array Course operators and sized native ABI deallocation.
// No default linker-generated allocator is changed. No new-handler,
// over-aligned, nothrow, or arbitrary Strict heap-safety claim.
static_assert(sizeof(std::size_t)==8 && sizeof(void*)==8);
static_assert(__BIGGEST_ALIGNMENT__>=16);
namespace {
void* required(std::size_t amount) {
    // The actual selected C allocator has its own bounded extent check.
    // Reject an impossible count before the provider or any faulty size
    // normalization; this path is a typed exception, not an OOM attempt.
    if(amount>static_cast<std::size_t>(__PTRDIFF_MAX__)-64) throw std::bad_alloc{};
    void* pointer=std::malloc(amount?amount:1);
    if(!pointer) throw std::bad_alloc{};
    return pointer;
}
void release(void* pointer) noexcept { std::free(pointer); }
}

namespace std {
bad_alloc::~bad_alloc() noexcept=default;
const char* bad_alloc::what()const noexcept{return "std::bad_alloc";}
bad_array_new_length::~bad_array_new_length() noexcept=default;
const char* bad_array_new_length::what()const noexcept{return "std::bad_array_new_length";}
}

void* operator new(std::size_t amount) { return required(amount); }
void* operator new[](std::size_t amount) { return required(amount); }
void operator delete(void* pointer) noexcept { release(pointer); }
void operator delete[](void* pointer) noexcept { release(pointer); }
void operator delete(void* pointer,std::size_t) noexcept { release(pointer); }
void operator delete[](void* pointer,std::size_t) noexcept { release(pointer); }

// The actual Course lowerer gives the replaceable C++ scalar/array
// operators above their cppgm_builtin_* names. Do not define those
// same canonical functions a second time. Sized delete overloads
// have their separate actual ABI entrypoints.

extern "C" [[noreturn]] void __cxa_throw_bad_array_new_length() {
    throw std::bad_array_new_length{};
}
