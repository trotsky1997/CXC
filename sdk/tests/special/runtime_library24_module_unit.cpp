// SPDX-License-Identifier: Apache-2.0
import std;
#include "runtime_ieee_test.hpp"

int main() {
    std::any value = std::string("owned");
    auto copied = value;
    std::any_cast<std::string&>(copied)[0] = 'O';
    runtime_unit::expect(std::any_cast<const std::string&>(value) == "owned");
    runtime_unit::expect(std::any_cast<const std::string&>(copied) == "Owned");
    char storage[12]{};
    std::ospanstream output{std::span<char>(storage)};
    output << 42 << ':' << true;
    runtime_unit::expect(std::string_view(output.span().data(), output.span().size()) == "42:1");
    std::ispanstream input{std::span<const char>(storage, 2)};
    int number = 0;
    input >> number;
    runtime_unit::expect(number == 42);
    std::hive<int> values;
    auto stable = values.emplace(7);
    values.emplace(8);
    runtime_unit::expect(*stable == 7 && values.size() == 2);
    runtime_unit::expect(std::rotl(1u, 3) == 8u && std::popcount(15u) == 4);
    std::string_view pattern = "{:#06x}";
    runtime_unit::expect(std::format(std::runtime_format(pattern), 42) == "0x002a");
    using extent = std::extents<std::size_t, 3>;
    int a[]{1,2,3}, b[]{4,5,6}, result[3]{};
    std::mdspan<const int,extent> x(a), y(b);
    std::mdspan<int,extent> z(result);
    std::linalg::add(x,y,z);
    runtime_unit::expect(result[0] == 5 && result[2] == 9 && std::linalg::dot(x,y) == 32);
    runtime_unit::expect(std::numbers::phi > 1.6 && std::numbers::inv_sqrt3 < 0.58);
    runtime_unit::expect(std::numbers::ln10_v<float> > 2.3f && std::numbers::log2e > 1.4);
    return runtime_unit::finish();
}
