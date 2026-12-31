// SPDX-License-Identifier: Apache-2.0
#include "support/path_identity.h"
#include <set>
int main() {
    using Key=path_identity::Key;
    const Key one{0ul,~0ul}, two{1ul,0ul}, three{1ul,1ul}, copy{1ul,1ul};
    if (!(one < two && two < three && one < three)) return 1;
    if (two == one || three < two || three < three || !(three == copy)) return 2;
    if (!path_identity::equal(three,copy) || path_identity::equal(one,two)) return 3;
    std::set<Key> keys;
    if (!keys.insert(three).second || !keys.insert(one).second || !keys.insert(two).second) return 4;
    if (keys.insert(copy).second || keys.size()!=3 || keys.count(copy)!=1) return 5;
    auto it=keys.begin();
    if (!(*it==one)) return 6;
    ++it;
    if (!(*it==two)) return 7;
    ++it;
    if (!(*it==three)) return 8;
    ++it;
    if (it!=keys.end()) return 9;
    return 42;
}
