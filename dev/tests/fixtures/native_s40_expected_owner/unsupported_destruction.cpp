// SPDX-License-Identifier: Apache-2.0
#include <expected>
struct Fallible {
    ~Fallible() noexcept(false) {}
};
std::expected<void,Fallible> value;
