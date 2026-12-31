// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <sys/types.h>
using suseconds_t=long;
struct timeval { time_t tv_sec; suseconds_t tv_usec; };
static_assert(sizeof(timeval)==16 && __builtin_offsetof(timeval,tv_usec)==8);
