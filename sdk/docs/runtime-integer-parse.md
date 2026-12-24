# Runtime integer parsing

The freestanding C runtime provides `strtol`, `strtoul`, `strtoll`, `strtoull`, `atoi`, `atol`, and `atoll`. Conversion recognizes the C-locale ASCII whitespace characters, an optional sign, bases 2 through 36, and base zero (decimal, leading-zero octal, and `0x` hexadecimal). `endptr` points to the first unconsumed character; on no conversion it points to the original input. Invalid bases set `EINVAL` (22), and representational overflow sets `ERANGE` (34). `cxcrt_errno_location()` returns the runtime thread-local error slot. Successful conversions do not clear that slot.

Unsigned conversions apply unsigned modular negation to a parsed negative magnitude, while range checking uses the unsigned result type's maximum. The `atoi` family uses decimal conversion and does not expose an end pointer. These are runtime source interfaces; this documentation makes no claim of hosted CRT ABI compatibility. Source has not been compiled or tested.
