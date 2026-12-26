// SPDX-License-Identifier: Apache-2.0
#pragma once
#if !defined(__linux__) || !defined(__x86_64__)
#error "Native clock helper requires Linux x86-64"
#endif
#include "kernel.hpp"
#include "clock_nanoseconds.hpp"
namespace cxc_native_clock {
// Existing cxcrt clock syscall, one physical ABI, no libc and no clock set.
static bool read_linux_clock(int clock,unsigned long long& out) noexcept {
    struct KernelTimespec {long seconds,fraction;};
    static_assert(sizeof(KernelTimespec)==16&&alignof(KernelTimespec)==8&&
                  __builtin_offsetof(KernelTimespec,seconds)==0&&
                  __builtin_offsetof(KernelTimespec,fraction)==8);
    KernelTimespec value{};
    if(::kernel(228,clock,reinterpret_cast<long>(&value))!=0||
        value.seconds<0||value.fraction<0||value.fraction>=1000000000L)return false;
    return checked_nanoseconds(static_cast<unsigned long long>(value.seconds),
                               static_cast<unsigned long long>(value.fraction),out);
}
}
