// SPDX-License-Identifier: Apache-2.0
#include <expected>
struct Issue {~Issue(){}};
std::expected<int&,Issue> value;
