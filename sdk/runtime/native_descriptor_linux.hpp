// SPDX-License-Identifier: Apache-2.0
#pragma once
// Linux x86-64 descriptor primitive implementation shared by the actual
// CXC capture redirect and selected ordinary Native system runtime.
// Raw results preserve the kernel's negative errno. No ambient errno,
// allocation, stdlib or implicit descriptor discovery.
#include "kernel.hpp"
#include "include/cx/checked_descriptor_result.hpp"

namespace cxc_native_descriptor {
constexpr int interrupted = -4;
constexpr int invalid = -22;

inline int duplicate_cloexec(int fd) noexcept {
    // F_DUPFD_CLOEXEC, lowest unused descriptor >=3; atomic CLOEXEC.
    for (unsigned attempt=0; attempt<8; ++attempt) {
        const long result=kernel(72,fd,1030,3);
        if (result != interrupted) return checked_descriptor_result(result);
    }
    return interrupted;
}

inline int replace(int from,int to) noexcept {
    // dup2 atomically replaces the destination. Same valid descriptor is
    // a no-op (including its flags); a bad source does not close to.
    for (unsigned attempt=0; attempt<8; ++attempt) {
        const long result=kernel(33,from,to);
        if (result != interrupted) return checked_descriptor_result(result);
    }
    return interrupted;
}

inline int flags(int fd) noexcept {
    // F_GETFD, no descriptor mutation.
    for (unsigned attempt=0; attempt<8; ++attempt) {
        const long result=kernel(72,fd,1);
        if (result != interrupted) return checked_descriptor_result(result);
    }
    return interrupted;
}

inline int close_owned(int& fd) noexcept {
    if (fd == -1) return 0;
    if (fd < -1) return invalid;
    const int old=fd;
    // On Linux close releases a valid descriptor even if reporting a
    // later I/O error/EINTR; never retry and risk a reused descriptor.
    fd=-1;
    return checked_descriptor_result(kernel(3,old));
}
} // namespace cxc_native_descriptor
