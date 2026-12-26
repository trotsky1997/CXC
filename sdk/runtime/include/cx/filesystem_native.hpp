// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "filesystem_path_native.hpp"
extern "C" int cx_fs_create_directory(const cx_fs_char*, __SIZE_TYPE__, bool*) noexcept;
extern "C" int cx_fs_remove(const cx_fs_char*, __SIZE_TYPE__, bool*) noexcept;
extern "C" int cx_fs_rename(const cx_fs_char*, __SIZE_TYPE__, const cx_fs_char*, __SIZE_TYPE__) noexcept;
extern "C" int cx_fs_resize(const cx_fs_char*, __SIZE_TYPE__, unsigned long long) noexcept;
// copy options: 0 fails if destination exists, 1 skips, 2 overwrites, 4 updates.
extern "C" int cx_fs_copy_file(const cx_fs_char*, __SIZE_TYPE__, const cx_fs_char*, __SIZE_TYPE__, unsigned, bool*) noexcept;
extern "C" int cx_fs_temp_path(cx_fs_char**, __SIZE_TYPE__*) noexcept;

struct cx_fs_directory;
extern "C" int cx_fs_directory_open(const cx_fs_char*, __SIZE_TYPE__, cx_fs_directory**) noexcept;
// On EOF name is null with error zero. A returned name is cx_fs_free-owned.
// Entries '.' and '..' are filtered by the runtime.
extern "C" int cx_fs_directory_next(cx_fs_directory*, cx_fs_char** name, __SIZE_TYPE__* length, int* type) noexcept;
extern "C" void cx_fs_directory_close(cx_fs_directory*) noexcept;
