#include <simd>
using V=std::simd::vec<unsigned,4>;
constexpr V a([](int i){return unsigned(i+1);});
constexpr auto b=std::clmul(a,3u);
constexpr auto c=std::simd::clmul(3u,a);
constexpr auto d=std::clmul(a,a);
static_assert(__cpp_lib_simd_clmul>=202611L&&b[2]==5u&&c[0]==3u&&d[1]==4u);
