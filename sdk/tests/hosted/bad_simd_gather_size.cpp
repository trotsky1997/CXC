#include <simd>
int a[4];
auto f=std::simd::partial_gather_from<std::simd::vec<int,3>>(a,std::simd::vec<int,4>(0));
