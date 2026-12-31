// SPDX-License-Identifier: Apache-2.0
#include <string>
#include <vector>
struct Owner {
    Owner(const std::string&);
};
struct Cursor {
    using iterator_category = std::forward_iterator_tag;
    std::string operator*() const;
    Cursor& operator++();
    bool operator!=(const Cursor&) const;
};
void refuse(Cursor first, Cursor last) { std::vector<Owner> values(first, last); }
