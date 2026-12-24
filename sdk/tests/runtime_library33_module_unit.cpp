// SPDX-License-Identifier: Apache-2.0
import std;
int main() {
    if (std::sinh(0.0) != 0.0 || std::cosh(0.0) != 1.0 || std::tanh(0.0) != 0.0) return 1;
    if (std::log10(1000.0) != 3.0 || std::roundeven(2.5) != 2.0 || std::roundeven(3.5) != 4.0) return 2;
    char* text = std::strndup("owned", 3);
    if (!text) return 3;
    const bool copied = text[0] == 'o' && text[1] == 'w' && text[2] == 'n' && text[3] == 0;
    std::free(text); if (!copied) return 4;
    std::array<int, 4> a{1, 2, 3, 4};
    std::array<int, 2> b{10, 20};
    int sum = 0;
    for (auto [first, second] : std::views::zip(a, b)) sum += first + second;
    if (sum != 33 || std::views::slide(a, 3).size() != 2) return 5;
    std::mdspan<int, std::extents<std::size_t, 2, 2>> source(a.data());
    auto selected = std::submdspan(source, std::full_extent, std::strided_slice{0, 2, 2});
    if (selected.extent(0) != 2 || selected.extent(1) != 1 || selected[1, 0] != 3) return 6;
    using remove_function = std::uintmax_t (*)(const std::filesystem::path&, std::error_code&) noexcept;
    using copy_function = void (*)(const std::filesystem::path&, const std::filesystem::path&,
                                   std::filesystem::copy_options, std::error_code&);
    remove_function remove = &std::filesystem::remove_all;
    copy_function copy = &std::filesystem::copy;
    return remove && copy ? 0 : 7;
}
