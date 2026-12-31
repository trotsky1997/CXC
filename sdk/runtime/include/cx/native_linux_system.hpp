// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__ || !defined(__linux__) || !defined(__x86_64__) || !defined(__CX_NATIVE_SYSTEM_ABI__)
#error "requires explicit Native Linux x86-64 system ABI"
#endif
#include <cerrno>

// Only the optional system ABI calls these external glibc functions.
// Its errno slot is independent of the selected runtime's errno slot.
// Capture the calling thread's positive Linux errno before any other
// operation, and never touch the selected slot after a successful call.
extern "C" int* __errno_location() noexcept;
namespace cx::native::linux_system {
inline int failed() noexcept {
    const int code=*__errno_location();
    errno=cx_errno_from_os(code);
    return -1;
}
inline int result(int code) noexcept { return code==-1?failed():code; }
}
