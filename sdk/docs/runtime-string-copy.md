# Runtime string copy and concatenation

The cxlibc runtime provides the C string routines `strcpy`, `strncpy`, `strcat`, and `strncat`, plus the wide-character routines `wcscpy`, `wcsncpy`, `wcscat`, and `wcsncat`.

All routines return the original destination pointer. The wide-character count arguments are measured in `wchar_t` code units. The unbounded copy and concatenation routines copy through the source terminator. The bounded copy routines copy at most the requested count; if the source terminates sooner, they fill the remaining count with zero code units. They do not append an extra terminator when the source length reaches the count. The bounded concatenation routines append at most the requested count of nonzero source code units and then write a terminator.

As with the C interfaces, callers must provide destinations large enough for the resulting data and must not rely on overlapping source and destination ranges. This source implements these routines with freestanding loops and does not depend on standard headers.
