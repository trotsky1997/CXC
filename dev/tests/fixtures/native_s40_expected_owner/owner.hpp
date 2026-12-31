// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <expected>
#include <string>
#include <vector>

struct Issue {
    std::string code,message;
    std::vector<int> context;
};
using Result=std::expected<std::vector<std::string>,Issue>;
using Status=std::expected<void,Issue>;
Result names(int count);
Status validate(int count);
