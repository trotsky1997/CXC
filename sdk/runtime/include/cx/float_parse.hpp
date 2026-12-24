// SPDX-License-Identifier: Apache-2.0
#pragma once

// C-locale (ASCII whitespace and '.' radix), IEEE binary32/binary64,
// nearest-even. Decimal and 0x hexadecimal forms, inf/infinity and nan(payload)
// are accepted. On overflow return signed infinity; on underflow return the
// rounded signed zero/subnormal. Both range cases set CX_ERANGE.
// Successful normal/zero conversion and no conversion preserve errno.
// end receives the first unconsumed byte, or the original text on no conversion.
extern "C" float strtof(const char* text, char** end) noexcept;
extern "C" double strtod(const char* text, char** end) noexcept;
extern "C" double atof(const char* text) noexcept;
