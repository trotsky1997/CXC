// SPDX-License-Identifier: Apache-2.0
#include <numeric>
#include <limits>

constexpr bool numeric_constexpr_tests() {
    if (std::gcd(48, 18) != 6 || std::lcm(6, 8) != 24) return false;
    if (std::midpoint(2, 7) != 4 || std::midpoint(7, 2) != 5) return false;
    if (std::midpoint(7u,2u)!=5u || std::gcd(-42,56u)!=14u || std::lcm(-6,8u)!=24u) return false;
    if (std::midpoint(std::numeric_limits<int>::min(),std::numeric_limits<int>::max())!=-1) return false;
    if (std::midpoint(std::numeric_limits<int>::max(),std::numeric_limits<int>::min())!=0) return false;
    if (std::midpoint(std::numeric_limits<double>::max(),std::numeric_limits<double>::max())!=std::numeric_limits<double>::max()) return false;
    int values[] = {1, 2, 3, 4};
    std::iota(values, values + 4, 1);
    if (std::accumulate(values, values + 4, 0) != 10) return false;
    if (std::inner_product(values, values + 4, values, 0) != 30) return false;
    int partial[4]{};
    std::partial_sum(values, values + 4, partial);
    if (partial[3] != 10) return false;
    int adjacent[4]{};
    std::adjacent_difference(values, values + 4, adjacent);
    if (adjacent[0] != 1 || adjacent[3] != 1) return false;
    if (std::reduce(values, values + 4, 0) != 10) return false;
    int inclusive[4]{};
    std::inclusive_scan(values, values + 4, inclusive);
    if (inclusive[3] != 10) return false;
    int exclusive[4]{};
    std::exclusive_scan(values, values + 4, exclusive, 0);
    if (exclusive[0] != 0 || exclusive[3] != 6) return false;
    double transformed[4]{};
    std::transform_inclusive_scan(values,values+4,transformed,std::plus<>{},[](int n){return n*0.5;});
    if(transformed[0]!=0.5 || transformed[3]!=5.0)return false;
    std::exclusive_scan(values,values+4,values,0);
    if(values[0]!=0 || values[3]!=6)return false;
    return true;
}
static_assert(numeric_constexpr_tests());

int main() {
    int values[4] = {2, 4, 6, 8};
    int output[4]{};
    std::iota(values, values + 4, 2);
    if (std::accumulate(values, values + 4, 0) != 14) return 1;
    if (std::inner_product(values, values + 4, values, 0) != 84) return 2;
    std::partial_sum(values, values + 4, output);
    if (output[3] != 14) return 3;
    std::adjacent_difference(values, values + 4, output);
    if (output[0] != 2 || output[3] != 1) return 4;
    if (std::reduce(values, values + 4, 1, [](int a, int b) { return a * b; }) != 120) return 5;
    std::exclusive_scan(values, values + 4, output, 0);
    if (output[3] != 9) return 6;
    return 0;
}
