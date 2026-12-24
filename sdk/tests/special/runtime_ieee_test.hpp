// SPDX-License-Identifier: Apache-2.0
#pragma once
namespace runtime_unit {
using u32 = __UINT32_TYPE__;
using u64 = __UINT64_TYPE__;
inline int failures = 0;
inline void expect(bool value) noexcept { if (!value) ++failures; }
template<class U, class T> U bits(T value) noexcept {
    U result;
    __builtin_memcpy(&result, &value, sizeof(result));
    return result;
}
template<class T, class U> T value(U raw) noexcept {
    T result;
    __builtin_memcpy(&result, &raw, sizeof(result));
    return result;
}
inline bool same(double x, u64 raw) noexcept { return bits<u64>(x) == raw; }
inline bool same(float x, u32 raw) noexcept { return bits<u32>(x) == raw; }
inline int finish() noexcept { return failures ? 1 : 0; }
}
