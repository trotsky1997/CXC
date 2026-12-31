// SPDX-License-Identifier: Apache-2.0
#pragma once
// Ordinary Native Linux-x64 C ABI; not a Strict or sandbox assertion.
// Only explicit caller-owned local directory/leaf resources, no PATH/shell.
extern "C" int cx_sys_fs_open_dir(const char*) noexcept;
extern "C" int cx_sys_fs_open_read(int,const char*) noexcept;
extern "C" int cx_sys_fs_open_exclusive(int,const char*) noexcept;
extern "C" int cx_sys_fs_read(int,unsigned char*,unsigned) noexcept;
extern "C" int cx_sys_fs_write(int,const unsigned char*,unsigned) noexcept;
extern "C" int cx_sys_fs_sync(int) noexcept;
extern "C" int cx_sys_fs_close(int) noexcept;
// Explicit caller-owned descriptors only. Duplicate returns a new CLOEXEC
// fd >=3; replace returns its destination fd or a raw negative errno.
// Replacing a different destination clears its CLOEXEC as dup2 specifies.
// close_owned consumes a valid slot once, and never retries Linux close.
// An already empty (-1) slot is a successful no-op. No ambient fd discovery.
extern "C" int cx_sys_fd_duplicate(int) noexcept;
extern "C" int cx_sys_fd_replace(int,int) noexcept;
extern "C" int cx_sys_fd_flags(int) noexcept;
extern "C" int cx_sys_fd_close_owned(int*) noexcept;
extern "C" int cx_sys_fs_rename(int,const char*,const char*) noexcept;
extern "C" int cx_sys_fs_unlink(int,const char*) noexcept;
extern "C" int cx_sys_env_get(const char* const*,const char*,unsigned char*,unsigned) noexcept;
extern "C" int cx_sys_run_task(int,const char*,const char*,const char* const*,unsigned,
    unsigned char*,unsigned,int*,int*,unsigned*) noexcept;
