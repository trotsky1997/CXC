// SPDX-License-Identifier: Apache-2.0
#include <cx/erased_local_callback.hpp>
struct Record {};
struct BadCall { bool operator()(int,int,Record&) noexcept(false) { return true; } };
int main() {
    BadCall value{};
    cx::rt::erased_local_callback<Record> callback;
    return callback.emplace(cx::rt::move(value)) ? 42 : 1;
}
