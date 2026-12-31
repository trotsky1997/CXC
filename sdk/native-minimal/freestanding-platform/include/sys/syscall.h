// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cx/native_linux_system.hpp>

// The CPS installer requires atomic publish, with no emulation on an
// unsupported filesystem. No variadic or arbitrary syscall entry point.
#define SYS_renameat2 316L
extern "C" int cx_system_renameat2(int,const char*,int,const char*,unsigned) noexcept asm("renameat2");
inline long syscall(long operation,int old_dir,const char* source,int new_dir,const char* dest,unsigned flags) noexcept {
    if(operation!=SYS_renameat2){errno=ENOSYS;return -1;}
    return cx::native::linux_system::result(cx_system_renameat2(old_dir,source,new_dir,dest,flags));
}
