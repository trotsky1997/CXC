// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cstddef>
#include <cx/native_exception_base.hpp>

// Selected caller-owned, nonallocating placement forms. These are the
// actual C++ overloads, independent of the existing ordinary allocation
// ABI and unique internal lifetime-slot placement tag. The caller must
// supply live, sufficiently large and suitably aligned writable storage.
inline void* operator new(std::size_t, void* storage) noexcept
{
    return storage;
}
inline void* operator new[](std::size_t, void* storage) noexcept
{
    return storage;
}
inline void operator delete(void*, void*) noexcept {}
inline void operator delete[](void*, void*) noexcept {}
