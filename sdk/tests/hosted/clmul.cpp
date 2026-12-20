#include <numeric>
#include <type_traits>
static_assert(std::clmul(3u,3u)==5u);
constexpr auto prod=std::widening_clmul(0x80000000u,3u);
static_assert(prod.low()==0x80000000u && prod.high()==1u);
static_assert(__cpp_lib_clmul>=202611L);
