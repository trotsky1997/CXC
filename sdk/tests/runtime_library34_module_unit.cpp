// SPDX-License-Identifier: Apache-2.0
import std;
int main() {
    if (std::asinh(0.0) != 0.0 || std::acosh(1.0) != 0.0 || std::atanh(0.0) != 0.0) return 1;
    if (std::ilogb(8.0) != 3 || std::ilogbf(0.5f) != -1 || std::ilogbl(1.0L) != 0) return 11;
    char destination[4] = {};
    const char source[4] = {'a', 'b', 'c', 0};
    if (std::memccpy(destination, source, 'b', 4) != destination + 2 || destination[1] != 'b') return 2;
    if (std::memset_explicit(destination, 0, 4) != destination || destination[1] != 0) return 3;
    auto value = std::expected<int, int>(40)
        | cx::transform([](int number) { return number + 2; })
        | cx::and_then([](int number) -> std::expected<int, int> { return number; });
    if (!value || *value != 42) return 4;
    std::array<int, 5> values{1, 2, 3, 4, 5};
    int sum = 0;
    for (auto [index, element] : values | std::views::stride(2) | std::views::enumerate)
        sum += static_cast<int>(index) + element;
    if (sum != 12) return 5;
    int groups = 0;
    std::array<int, 4> grouped{1, 2, 5, 6};
    for (auto chunk : grouped | std::views::chunk_by([](int a, int b) { return b == a + 1; })) {
        if (std::ranges::distance(chunk) != 2) return 6;
        ++groups;
    }
    if (groups != 2) return 7;
    char bytes[4] = {};
    std::size_t written = 0, consumed = 0;
    const char32_t scalar = static_cast<char32_t>(0x1f600);
    if (cx::encode_utf8_scalar(scalar, bytes, 4, written) != CX_UTF8_OK || written != 4) return 8;
    char32_t decoded = 0;
    if (cx::decode_utf8_scalar(bytes, written, decoded, consumed) != CX_UTF8_OK || decoded != scalar || consumed != 4) return 9;
    auto relative = cx::filesystem::lexically_relative(std::string_view("/a/b"), std::string_view("/a/c"),
                                                       cx::filesystem::path_spelling::posix);
    return relative == "../b" ? 0 : 10;
}
