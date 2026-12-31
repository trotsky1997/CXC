// SPDX-License-Identifier: Apache-2.0
#pragma once

#if defined(_WIN64)
using cx_fs_char = wchar_t;
#else
using cx_fs_char = char;
#endif
enum cx_fs_type : int {
    CX_FS_NONE=0, CX_FS_REGULAR=1, CX_FS_DIRECTORY=2, CX_FS_SYMLINK=3,
    CX_FS_BLOCK=4, CX_FS_CHARACTER=5, CX_FS_FIFO=6, CX_FS_SOCKET=7, CX_FS_UNKNOWN=8
};
struct cx_fs_info {
    int type;
    unsigned permissions;
    unsigned long long size, links, device, inode;
    long long modified_seconds;
    unsigned modified_nanoseconds;
};
// Every input has an explicit code-unit length and must have a trailing NUL.
// Embedded NULs are rejected. Returns zero or a positive CX errno value.
extern "C" int cx_fs_status(const cx_fs_char*, __SIZE_TYPE__, bool, cx_fs_info*) noexcept;
extern "C" int cx_fs_create_directory(const cx_fs_char*, __SIZE_TYPE__, bool*) noexcept;
extern "C" int cx_fs_create_directory_mode(const cx_fs_char*, __SIZE_TYPE__, unsigned, bool*) noexcept;
extern "C" int cx_fs_read_symlink(const cx_fs_char*,__SIZE_TYPE__,cx_fs_char**,__SIZE_TYPE__*) noexcept;
extern "C" int cx_fs_create_link(const cx_fs_char*,__SIZE_TYPE__,const cx_fs_char*,__SIZE_TYPE__,unsigned) noexcept;
extern "C" int cx_fs_remove(const cx_fs_char*, __SIZE_TYPE__, bool*) noexcept;
extern "C" int cx_fs_rename(const cx_fs_char*, __SIZE_TYPE__, const cx_fs_char*, __SIZE_TYPE__) noexcept;
// copy options: 0 fails if destination exists, 1 skips, 2 overwrites, 4 updates.
extern "C" int cx_fs_copy_file(const cx_fs_char*, __SIZE_TYPE__, const cx_fs_char*, __SIZE_TYPE__, unsigned, bool*) noexcept;
// Successful path results are allocated by the real cxcrt allocator,
// carry an explicit unit count and trailing NUL, and are cx_fs_free-owned.
extern "C" int cx_fs_current_path(cx_fs_char**, __SIZE_TYPE__*) noexcept;
extern "C" int cx_fs_absolute(const cx_fs_char*, __SIZE_TYPE__, cx_fs_char**, __SIZE_TYPE__*) noexcept;
extern "C" int cx_fs_set_current_path(const cx_fs_char*, __SIZE_TYPE__) noexcept;
extern "C" int cx_fs_canonical(const cx_fs_char*,__SIZE_TYPE__,cx_fs_char**,__SIZE_TYPE__*) noexcept;
extern "C" void cx_fs_free(void*) noexcept;

struct cx_fs_directory;
extern "C" int cx_fs_directory_open(const cx_fs_char*, __SIZE_TYPE__, cx_fs_directory**) noexcept;
// On EOF name is null with error zero. A returned name is cx_fs_free-owned.
// Entries '.' and '..' are filtered by the runtime.
extern "C" int cx_fs_directory_next(cx_fs_directory*, cx_fs_char** name, __SIZE_TYPE__* length, int* type) noexcept;
extern "C" void cx_fs_directory_close(cx_fs_directory*) noexcept;
