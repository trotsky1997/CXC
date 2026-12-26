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
extern "C" int cx_sys_fs_rename(int,const char*,const char*) noexcept;
extern "C" int cx_sys_fs_unlink(int,const char*) noexcept;
extern "C" int cx_sys_env_get(const char* const*,const char*,unsigned char*,unsigned) noexcept;
extern "C" int cx_sys_run_task(int,const char*,const char*,const char* const*,unsigned,
    unsigned char*,unsigned,int*,int*,unsigned*) noexcept;
