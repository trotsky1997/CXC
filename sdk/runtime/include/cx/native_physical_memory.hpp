// SPDX-License-Identifier: Apache-2.0
#pragma once
#if !defined(__CPPGM__) || !defined(__linux__) || !defined(__x86_64__) || \
    !defined(__STDC_HOSTED__) || __STDC_HOSTED__ != 0
#error "cx/native_physical_memory.hpp requires selected Native Linux x64 freestanding"
#endif
// Query total usable main memory bytes from the actual Linux kernel.
// Zero means refusal/unavailable/unrepresentable; not an estimate,
// setter, amount currently free, cgroup limit or generic sysconf API.
extern "C" unsigned long long cxcrt_physical_memory_bytes() noexcept;
