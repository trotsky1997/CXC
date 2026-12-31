// SPDX-License-Identifier: Apache-2.0
#include <string>
#include <span>
#include <vector>

int checked_span(unsigned pos) {
    int values[] = {41,42};
    std::span<const int> slice(values,2);
    if (pos >= slice.size()) return -1;
    return slice[pos];
}
int checked_text(int pos) {
    const std::string& kept = std::string("ab");
    std::string_view text = kept;
    if (pos >= 0 && pos < text.size()) {
        return text[pos];
    } else {
        return -1;
    }
}
int checked_vector(int pos) {
    const std::vector<int>& kept = std::vector<int>{40,41,42};
    std::span<const int> slice(kept);
    if (pos < 0 || pos >= slice.size()) return -1;
    return slice[pos];
}
int inclusive(unsigned pos) {
    char bytes[] = "abc";
    std::string_view text(bytes,3);
    if (pos <= 2) return text[pos];
    return 0;
}
int promoted_index(int pos) {
    int values[] = {41,42};
    std::span<const int> slice(values,2);
    if (pos >= slice.size()) return -1;
    return slice[pos];
}
int main() {
    if (checked_span(1) != 42 || checked_span(2) != -1 || checked_span(~0u) != -1) return 1;
    if (checked_text(-1) != -1 || checked_text(1) != 'b' || checked_text(2) != -1) return 2;
    if (checked_vector(-1) != -1 || checked_vector(2) != 42 || checked_vector(3) != -1) return 3;
    if (inclusive(2) != 'c' || inclusive(3) != 0) return 4;
    if (promoted_index(-1) != -1 || promoted_index(1) != 42 || promoted_index(2) != -1) return 5;
    return 42;
}
