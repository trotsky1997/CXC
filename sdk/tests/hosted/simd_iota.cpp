#include <simd>
#include <type_traits>
static_assert(__cpp_lib_simd>=202606);
static_assert(__cpp_lib_simd_bitops>=202607);
static_assert(__cpp_lib_simd_permutations>=202506);
using namespace std::simd;
static_assert(iota<int> == 0 && iota<float> == 0.f);
static_assert(iota<vec<int,3>>[2] == 2);
static_assert(iota<vec<double,5>>[4] == 4.);
static_assert(iota<vec<unsigned char,16>>[15] == 15);
