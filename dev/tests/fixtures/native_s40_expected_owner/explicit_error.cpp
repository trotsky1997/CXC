// SPDX-License-Identifier: Apache-2.0
#include <expected>
struct Error {
    explicit Error(int) {}
    Error(Error&&) noexcept {}
};
std::expected<int,Error> convert() { return std::unexpected(7); }
