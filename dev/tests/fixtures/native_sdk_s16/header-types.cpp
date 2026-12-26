#include <cstdint>
#include <cstddef>
#include <climits>
#include <cstring>
static_assert(CHAR_BIT == 8);
static_assert(sizeof(std::int8_t) == 1);
static_assert(sizeof(std::uint16_t) == 2);
static_assert(sizeof(std::int32_t) == 4);
static_assert(sizeof(std::uint64_t) == 8);
static_assert(sizeof(std::intptr_t) == sizeof(void*));
static_assert(sizeof(std::size_t) == 8);
static_assert(sizeof(std::ptrdiff_t) == 8);
static_assert(alignof(std::max_align_t) == 16);
static_assert(INT32_MAX == 2147483647);
static_assert(UINT32_MAX == 4294967295U);
static_assert(INT64_C(9223372036854775807) == LONG_MAX);
static_assert(SIZE_MAX == UINT64_MAX);
struct Packet { char first; int second; };
static_assert(offsetof(Packet, second) == 4);
constexpr int exact(long int) { return 42; }
constexpr int exact(long long int) { return 1; }
static_assert(exact(std::int64_t{0}) == 42);
int main() { return exact(std::int64_t{0}); }
