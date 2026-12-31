// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "filesystem_path_native.hpp"
extern "C" int cx_fs_resize(const cx_fs_char*, __SIZE_TYPE__, unsigned long long) noexcept;
extern "C" int cx_fs_temp_path(cx_fs_char**, __SIZE_TYPE__*) noexcept;
