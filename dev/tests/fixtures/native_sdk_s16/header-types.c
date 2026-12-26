#include <stdint.h>
#include <stddef.h>
#include <limits.h>
#include <string.h>
_Static_assert(CHAR_BIT == 8, "byte width");
_Static_assert(sizeof(int8_t) == 1, "int8");
_Static_assert(sizeof(uint16_t) == 2, "uint16");
_Static_assert(sizeof(int32_t) == 4, "int32");
_Static_assert(sizeof(uint64_t) == 8, "uint64");
_Static_assert(sizeof(size_t) == sizeof(void*), "size role");
_Static_assert(sizeof(ptrdiff_t) == 8, "difference role");
_Static_assert(_Alignof(max_align_t) == 16, "maximum fundamental alignment");
_Static_assert(INT32_MAX == 2147483647, "int32 maximum");
_Static_assert(INT32_WIDTH == 32 && SIZE_WIDTH == 64 && BOOL_WIDTH == 1, "C23 target widths");
_Static_assert(UINT32_MAX == 4294967295U, "uint32 maximum");
_Static_assert(INT64_C(9223372036854775807) == LONG_MAX, "long identity");
_Static_assert(_Generic((int64_t)0, long: 1, default: 0), "exact LP64 role");
struct Packet { char first; int second; };
_Static_assert(offsetof(struct Packet, second) == 4, "member offset");
int main(void) { return INT32_C(42); }
