// SPDX-License-Identifier: Apache-2.0
// Compile only. Bounds are not sufficient on these paths.
#include <span>
#include <string_view>

int off_by_one(unsigned pos) {
    int values[] = {41,42};
    std::span<const int> slice(values,2);
    if (pos > slice.size()) return -1;
    return slice[pos];
}
int wrong_constant(unsigned pos) {
    char bytes[] = "ab";
    std::string_view text(bytes,2);
    if (pos < 3) return text[pos];
    return -1;
}
int wrong_object(unsigned pos) {
    int values[] = {41,42};
    std::span<const int> slice(values,1);
    std::span<const int> other(values,2);
    if (pos < other.size()) return slice[pos];
    return -1;
}
int wrong_variable(unsigned pos,unsigned next) {
    int values[] = {41,42};
    std::span<const int> slice(values,2);
    if (pos >= slice.size()) return -1;
    return slice[next];
}
int modified(unsigned pos) {
    int values[] = {41,42};
    std::span<const int> slice(values,2);
    if (pos >= slice.size()) return -1;
    ++pos;
    return slice[pos];
}
int ignored_sign(int pos) {
    int values[] = {41,42};
    std::span<const int> slice(values,2);
    if (pos >= 0u && pos < 2) return slice[pos];
    return -1;
}
int no_lower_bound(int pos) {
    int values[] = {41,42};
    std::span<const int> slice(values,2);
    if (pos >= 2) return -1;
    return slice[pos];
}
