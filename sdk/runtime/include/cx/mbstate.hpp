// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx/mbstate.hpp belongs to the freestanding SDK; use the hosted standard headers"
#endif
// The freestanding SDK owns this ABI. UTF-16, UTF-32, wchar conversion and
// stream positions all use this exact type; no host mbstate_t is reinterpreted.
typedef struct cx_mbstate {
    unsigned char pending[4];
    unsigned char count;
    unsigned char expected;
    unsigned short surrogate;
} mbstate_t;
typedef __SIZE_TYPE__ size_t;
namespace std { using ::mbstate_t; using ::size_t; }
