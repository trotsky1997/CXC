// SPDX-License-Identifier: Apache-2.0
// Compile only. The bad examples deliberately outlive a full-expression.
#include <string>
#include <span>
#include <vector>

int expired_string() {
    std::string_view text = std::string("abc");
    return text.front();
}
int expired_vector() {
    std::span<const int> slice(std::vector<int>{41,42});
    return slice[1];
}
int borrowed_bytes() {
    std::string_view text(std::string("abc").data(), 2);
    return text[1];
}
int read(std::span<const int> input) { return input.back(); }
int temporary_reader() {
    std::span<const int> slice(std::vector<int>(2,42));
    return read(slice);
}
int rebound() {
    std::string_view text = std::string("old");
    char bytes[] = "new";
    text = std::string_view(bytes,3);
    return text.front();
}
int ended_reference() {
    std::string_view text;
    {
        const std::string& kept = std::string("abc");
        text = std::string_view(kept.data(), kept.size());
    }
    return text.front();
}
