// SPDX-License-Identifier: Apache-2.0
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>

struct Hash {
    unsigned salt;
    std::size_t operator()(int value) const noexcept { return unsigned(value) ^ salt; }
};
struct Equal {
    int marker;
    bool operator()(int left, int right) const noexcept { return left == right; }
};

int main() {
    using Table = std::unordered_map<int, std::string, Hash, Equal>;
    Table left(8, Hash{3}, Equal{9}), right(32, Hash{7}, Equal{2});
    left.emplace(1, "abc");
    right.emplace(2, "xyz");
    auto before = left.begin();
    auto* address = &before->second;
    auto left_buckets = left.bucket_count();
    auto right_buckets = right.bucket_count();
    left.swap(right);
    if (before != right.begin() || &right.at(1) != address || left.at(2) != "xyz") return 1;
    if (left.bucket_count() != right_buckets || right.bucket_count() != left_buckets) return 2;
    if (left.hash_function().salt != 7 || right.key_eq().marker != 9) return 3;
    right.swap(right);
    if (right.erase(before) != right.end() || !right.empty()) return 4;
    std::swap(left, right);
    if (!left.empty() || !right.contains(2)) return 5;
    std::string text("a\0bcde", 6);
    const std::string_view overlap(text.data(), 4);
    text.replace(1, 2, overlap);
    if (text != std::string("aa\0bccde", 8)) return 6;
    text.replace(2, 3, std::string_view{});
    if (text != "aacde") return 7;
    text.replace(0, 2, "A");
    return text == "Acde" ? 42 : 8;
}
