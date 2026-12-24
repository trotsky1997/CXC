// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <cx/stdio.hpp>
#include "mbstate.hpp"

// cxlib's file position is an owning, C-compatible snapshot of a byte offset.
// It deliberately does not expose or depend on the host CRT's fpos_t layout.
typedef struct cx_fpos_t
{
    long long offset;
    mbstate_t conversion;
} fpos_t;

#ifdef __cplusplus
extern "C" {
#endif

int fgetpos(FILE* stream, fpos_t* position);
int fsetpos(FILE* stream, const fpos_t* position);
int cx_stdio_capture_position(FILE*,fpos_t*) noexcept;
int cx_stdio_restore_position(FILE*,const fpos_t*) noexcept;

#ifdef __cplusplus
}
#endif

namespace std
{
using ::fpos_t;
using ::fgetpos;
using ::fsetpos;
}
