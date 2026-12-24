// SPDX-License-Identifier: Apache-2.0
#pragma once

// cxlib's fixed English error text interface. This header declares these
// functions only; it does not claim complete ISO C or POSIX libc support.
extern "C" const char* cx_strerror(int error_number) noexcept;
extern "C" char* strerror(int error_number) noexcept;
