// SPDX-License-Identifier: Apache-2.0
#include <ratio>
#include <chrono>
#include <type_traits>

static_assert(std::ratio<6, -8>::num == -3);
static_assert(std::ratio<6, -8>::den == 4);
static_assert(std::ratio<0, -7>::num == 0);
static_assert(std::ratio<0, -7>::den == 1);
static_assert(std::ratio_add<std::ratio<1, 6>, std::ratio<1, 3>>::num == 1);
static_assert(std::ratio_add<std::ratio<1, 6>, std::ratio<1, 3>>::den == 2);
static_assert(std::ratio_subtract<std::ratio<3, 4>, std::ratio<1, 2>>::num == 1);
static_assert(std::ratio_subtract<std::ratio<3, 4>, std::ratio<1, 2>>::den == 4);
static_assert(std::ratio_multiply<std::ratio<6, 35>, std::ratio<14, 9>>::num == 4);
static_assert(std::ratio_multiply<std::ratio<6, 35>, std::ratio<14, 9>>::den == 15);
static_assert(std::ratio_divide<std::ratio<3, 5>, std::ratio<9, 10>>::num == 2);
static_assert(std::ratio_divide<std::ratio<3, 5>, std::ratio<9, 10>>::den == 3);
static_assert(std::ratio_equal_v<std::ratio<2, 4>, std::ratio<1, 2>>);
static_assert(std::ratio_less_v<std::ratio<-1, 3>, std::ratio<0>>);
static_assert(std::ratio_less_equal_v<std::ratio<1, 2>, std::ratio<2, 4>>);
static_assert(std::ratio_greater_v<std::ratio<3, 4>, std::ratio<2, 3>>);
static_assert(std::ratio_greater_equal_v<std::ratio<3, 4>, std::ratio<2, 3>>);
static_assert(std::kilo::num == 1000 && std::kilo::den == 1);
static_assert(std::micro::num == 1 && std::micro::den == 1000000);
static_assert(std::ratio_equal<std::ratio<2,4>,std::ratio<1,2>>::value);
static_assert(std::is_base_of_v<std::true_type,std::ratio_less<std::ratio<1,2>,std::ratio<2,3>>>);
static_assert(std::is_same_v<std::ratio_add<std::ratio<1,6>,std::ratio<1,3>>,std::ratio<1,2>>);
using huge=std::ratio<__INTMAX_MAX__>;
static_assert(std::ratio_divide<huge,huge>::num==1&&std::ratio_divide<huge,huge>::den==1);
using near_half=std::ratio<1,(__INTMAX_MAX__-1)>;
static_assert(std::ratio_add<near_half,near_half>::den==(__INTMAX_MAX__-1)/2);
using duration=std::common_type_t<std::chrono::duration<int,std::ratio<1,3>>,std::chrono::duration<int,std::ratio<1,2>>>;
static_assert(std::ratio_equal_v<typename duration::period,std::ratio<1,6>>);

int main() {}
