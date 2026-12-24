// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "stdio.hpp"

// Native stream adoption. On success the stream owns the handle and fclose
// releases it. On failure ownership remains with the caller. The caller must
// supply a synchronous, seekable or nonseekable native handle with matching
// access. Linux uses an integer file descriptor, Windows a HANDLE value.
enum : unsigned
{
    cx_stdio_native_read = 1,
    cx_stdio_native_write = 2
};
extern "C" FILE* cx_stdio_adopt_native(__UINTPTR_TYPE__ handle, unsigned access) noexcept;

// Creates a binary update stream whose backing file is removed on close.
extern "C" FILE* tmpfile() noexcept;
namespace std { using ::tmpfile; }
