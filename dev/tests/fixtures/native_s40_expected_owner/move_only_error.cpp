// SPDX-License-Identifier: Apache-2.0
#include <expected>
struct Error {
    Error(const Error&)=delete;
    Error(Error&&) noexcept {}
};
void checked(std::expected<int,Error>& result) { result.value(); }
