// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <fcntl.h>
#define LOCK_SH 1
#define LOCK_EX 2
#define LOCK_NB 4
#define LOCK_UN 8
extern "C" inline int flock(int fd,int operation) noexcept {
    return cx::native::linux_io::result(cx_linux_flock(fd,operation));
}
