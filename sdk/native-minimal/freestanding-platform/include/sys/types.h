// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__ || !defined(__linux__) || !defined(__x86_64__)
#error "selected filesystem ABI requires Native freestanding Linux x86-64"
#endif
#include <stddef.h>
using ssize_t = long;
using off_t = long;
using pid_t = int;
using uid_t = unsigned;
using gid_t = unsigned;
using mode_t = unsigned;
using dev_t = unsigned long;
using ino_t = unsigned long;
using nlink_t = unsigned long;
using blksize_t = long;
using blkcnt_t = long;
using time_t = long;
static_assert(sizeof(long)==8 && sizeof(void*)==8 && sizeof(int)==4);
