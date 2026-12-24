// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "filesystem_native.hpp"

// Native ABI. Returns zero or a positive CX errno value. All byte counts are
// zero on failure. The input follows the filesystem_native.hpp path contract.
struct cx_fs_space_info {
    unsigned long long capacity;
    unsigned long long free;
    unsigned long long available;
};
extern "C" int cx_fs_space(const cx_fs_char*, __SIZE_TYPE__, cx_fs_space_info*) noexcept;

#ifndef CX_FS_SPACE_NATIVE_ONLY
#include "filesystem.hpp"
#include "errno.hpp"

namespace std::filesystem {
struct space_info {
    uintmax_t capacity;
    uintmax_t free;
    uintmax_t available;
};

inline space_info space(const path& p, error_code& code) noexcept {
    cx_fs_space_info info{};
    const int result = cx_fs_space(p.c_str(), p.native().size(), &info);
    cx::detail::fs::error(code, result);
    if (result) return {uintmax_t(-1), uintmax_t(-1), uintmax_t(-1)};
    return {static_cast<uintmax_t>(info.capacity), static_cast<uintmax_t>(info.free),
            static_cast<uintmax_t>(info.available)};
}

inline space_info space(const path& p) {
    error_code code;
    auto result = space(p, code);
    if (code) cx::detail::fs::raise("space", p, code);
    return result;
}
}

#endif
