// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <sys/types.h>
struct iovec { void* iov_base; size_t iov_len; };
static_assert(sizeof(iovec)==16 && __builtin_offsetof(iovec,iov_len)==8);
