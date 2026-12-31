// SPDX-License-Identifier: Apache-2.0
#include <array>
#include <cstdint>
#include <limits>
#include <set>
#include <span>
#include <type_traits>
#include <unordered_set>
#include <utility>
#include <vector>

template<class T> concept ConstRvalue = requires(T&& value) { std::as_const(std::move(value)); };
static_assert(!ConstRvalue<int>);
static_assert(std::array{3, 33, 0} > std::array{3, 31, 0});
static_assert(std::array{3, 33, 0} >= std::array{3, 33, 0});
static_assert(std::array<int, 0>{} <= std::array<int, 0>{});
static_assert(std::pair{4, 9} <= std::pair{5, 1});
static_assert(std::pair{5, 1} >= std::pair{5, 1});
int main() {
    using Ordinal=std::uint16_t;
    std::unordered_set<Ordinal> tags;
    for (unsigned int value : {0u, 1u, 256u, 32768u, 65535u}) {
        const auto key=static_cast<Ordinal>(value);
        if (!tags.insert(key).second || tags.insert(key).second || !tags.contains(key)) return 1;
    }
    if (tags.size()!=5 || tags.contains(255)) return 2;
    std::set<int,std::greater<>> descending;
    descending.insert(4);
    descending.insert(9);
    if (*descending.begin()!=9 || !std::greater<>{}(9L,4)) return 6;
    std::vector<unsigned char> bytes;
    bytes.push_back(17);
    bytes.push_back(25);
    auto input=std::span(std::as_const(bytes));
    auto output=std::span(bytes);
    static_assert(std::is_same_v<decltype(input),std::span<const unsigned char>>);
    static_assert(std::is_same_v<decltype(output),std::span<unsigned char>>);
    if (input.data()!=bytes.data() || output.data()!=bytes.data() || input.first(1)[0]!=17) return 3;
    output[0]=static_cast<unsigned char>(output[0]+input.subspan(1)[0]);
    if (input[0]!=42 || bytes[0]!=42) return 4;
    const auto nan=std::numeric_limits<double>::quiet_NaN();
    const std::pair<double,int> left{nan,0}, right{nan,1};
    if (left<right || left<=right || left>=right || left>right) return 5;
    return 42;
}
