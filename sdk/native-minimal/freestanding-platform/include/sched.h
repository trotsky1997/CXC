// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__ || !defined(__linux__) || !defined(__x86_64__) || !defined(__CX_NATIVE_SYSTEM_ABI__)
#error "selected sched.h requires explicit Native Linux x86-64 system ABI"
#endif
extern "C" int sched_yield() noexcept;
