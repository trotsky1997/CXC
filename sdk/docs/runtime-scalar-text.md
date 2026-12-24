# cxlibc scalar math and text

This development runtime exposes its implementations through ordinary freestanding SDK headers and `import std`. The implementation sources belong to the `cxlibc` native package. These sources use no hosted FILE, CRT float conversion, or hosted libm.

## Numeric entrypoints

The supported scalar ABI is IEEE binary32 (`float`) and binary64 (`double`) on the SDK's x86-64 Linux and Windows targets. Algorithms round to nearest, ties to even. They do not read or change a floating environment. The freestanding overlays advertise `math_errhandling == MATH_ERRNO`; floating exception flags and dynamic rounding modes are outside this subset. Long double and a complete libm are not part of this delivery. The later bounded exp/log/trigonometric implementation is described in runtime-elementary-owned.md.

Both double and `f` entrypoints are implemented for:

- `frexp`, `ldexp`, `scalbn`, `modf`;
- `fmod` and `remainder` (nearest integral quotient, ties to an even quotient);
- `sqrt`;
- `nextafter`, `ilogb`, `logb`.

Declarations are available from `<cmath>` and `<math.h>`. The C++ overloads supplied by the bundled standard headers remain available; `std.cppm` exports supported names. Calling an unsupported long-double library entrypoint is outside the binary32/binary64 ABI.

Signed zeros and subnormals are preserved where required. NaNs are quieted while retaining their payload and sign. Domain errors such as a negative square root or a zero remainder divisor return a quiet NaN and set `EDOM`. Scaling overflow returns signed infinity with `ERANGE`; scaling into the subnormal range sets `ERANGE` when bits are lost, including a rounded zero. `nextafter` sets `ERANGE` for overflow or a step into a subnormal/zero result. `ilogb(0/NaN/infinity)` sets `EDOM` and returns `FP_ILOGB0`, `FP_ILOGBNAN`, or `INT_MAX`; the first two constants are `INT_MIN`. `logb(0)` returns negative infinity with `ERANGE`.

## C-locale floating text

`strtof`, `strtod`, and `atof` are available through `<cstdlib>`/`<stdlib.h>` and `import std`. They accept ASCII whitespace, an optional sign, a decimal radix point, decimal exponents, `0x` hexadecimal values with optional binary exponents, `inf`/`infinity`, and `nan` with an optional ASCII alphanumeric or underscore payload. Keywords are case insensitive. The radix is always `.`. NaN payload spelling is consumed but not encoded into the returned payload.

Conversion uses a fixed-storage exact integer ratio and one nearest-even rounding step. Further significant digits contribute a sticky bit, so input length does not allocate memory. A malformed exponent remains unconsumed. No conversion returns zero and leaves `endptr` at the original input, including whitespace and sign. Overflow returns signed infinity; underflow returns the rounded signed zero or subnormal. Both range cases set `ERANGE`. Every nonzero conversion yielding a subnormal is reported as underflow, including an exact hexadecimal subnormal. Normal success, exact zero, and no conversion preserve errno. A null input is a defensive extension returning zero with `EINVAL`.

The existing integer/string `printf` subset remains separate. Floating text parsing does not imply floating `printf` support.

## Unicode scalar ranges

`<cuchar>`/`<uchar.h>` additionally expose `<cx/utf32.hpp>`:

- `cx_utf8_to_utf32` / `cx_utf32_to_utf8` use explicit ranges of unsigned scalars.
- `cx::text::utf8_to_utf32` / `utf32_to_utf8` accept actual `char32_t` storage, including u32string buffers.

The converters preserve embedded U+0000 and reject overlong UTF-8, truncated sequences, surrogates, and values beyond U+10FFFF. They do not insert or strip a BOM or substitute replacement characters. A short output writes a complete prefix, never part of a scalar, and reports the full required count for valid input. Invalid input reports the valid prefix. Counts distinguish UTF-8 bytes and UTF-32 scalars. These range operations do not claim to implement the locale-dependent standard restartable multibyte functions merely declared by bundled C headers.

## UTC calendar parsing

`<ctime>`/`<time.h>` expose the self-owned `cx::calendar` API alongside bundled standard declarations. Its `fields` structure is distinct from a hosted `tm`.

`cx_calendar_parse_iso8601` parses exactly `YYYY-MM-DD[T or space]hh:mm:ss[.fraction][Z|z|+hh:mm|-hh:mm]`. Years have four digits, fractions have one through nine digits, and omitted zones mean UTC. Leap seconds and timezone databases are not represented. `parse_iso8601` is the value-returning C++ wrapper.

The parser reports the first syntax failure offset. Invalid dates, clock values, or numeric zone ranges return `parse_status::range` with the parsed value's end offset. Output seconds and nanoseconds are committed only on success. Trailing bytes remain unconsumed. Conversion uses the existing proleptic Gregorian implementation, including year zero.

## Self-owned byte lines

`<cstdio>`/`<stdio.h>` expose the own-FILE byte interfaces:

- `cxstdio::read_line` accepts a fixed buffer, preserves embedded NUL, reports newline completion, a full prefix, EOF, or IO error, and terminates a positive-capacity buffer. Capacity one consumes no input.
- `cxstdio::write_span` returns the accepted byte count and any IO failure.
- POSIX-style global `getline`/`getdelim` grow a caller-owned buffer with cxlibc `realloc`; release it with `free`. Counts include the delimiter and exclude the terminator. A final unterminated line returns its byte count; EOF before any byte returns -1 without changing errno. Accepted prefixes remain terminated if a later allocation or IO error occurs.

These APIs use cxlib's real stream state, seek positions, EOF/error indicators, and close semantics. They add no implicit newline or CRLF conversion.

## Unit source entrypoints

Source cases are registered in `sdk/tests/run.py` as `cxlibc-math-scale`, `cxlibc-math-remainder`, `cxlibc-math-sqrt`, `cxlibc-math-next`, `cxlibc-float-parse`, `cxlibc-utf32`, `cxlibc-calendar-parse`, `cxlibc-stdio-line`, and `cxlibc-text-module`. They exercise standard headers, `import std`, deterministic bit values, numeric errors, typed Unicode storage, calendar output commitment, binary lines, buffer growth, and resource closure.

This delivery contains source and test-source changes only. No compilation, runtime execution, test execution, audit, baseline, or hash work was performed.
