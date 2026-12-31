// SPDX-License-Identifier: Apache-2.0
#include "owner.hpp"

Status validate(int count) {
    if (count<0) return std::unexpected(Issue{"count","negative count at the input boundary",{count,0}});
    return {};
}
Result names(int count) {
    if (auto valid=validate(count); !valid) return std::unexpected(valid.error());
    std::vector<std::string> values;
    for (int i=0;i<count;++i) values.emplace_back("an independently owned string payload");
    return values;
}
