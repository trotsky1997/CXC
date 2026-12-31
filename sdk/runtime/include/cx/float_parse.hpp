// SPDX-License-Identifier: Apache-2.0
#pragma once

// C-locale (ASCII whitespace and '.' radix), IEEE binary32/binary64 and guarded Linux x87,
// nearest-even. Decimal and 0x hexadecimal forms, inf/infinity and nan(payload)
// are accepted. On overflow return signed infinity; on underflow return the
// rounded signed zero/subnormal. Both range cases set CX_ERANGE.
// Successful normal/zero conversion and no conversion preserve errno.
// end receives the first unconsumed byte, or the original text on no conversion.
extern "C" float strtof(const char* text, char** end) noexcept;
extern "C" double strtod(const char* text, char** end) noexcept;
extern "C" double atof(const char* text) noexcept;
#if defined(__linux__) && defined(__x86_64__) && __LDBL_MANT_DIG__ == 64 && __LDBL_MAX_EXP__ == 16384
extern "C" long double strtold(const char* text, char** end) noexcept;
#endif
