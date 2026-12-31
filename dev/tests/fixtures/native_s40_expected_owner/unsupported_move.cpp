// SPDX-License-Identifier: Apache-2.0
#include <expected>
struct Fallible {
    Fallible()=default;
    Fallible(Fallible&&) noexcept(false) {}
};
std::expected<Fallible,int> value;
