// SPDX-License-Identifier: Apache-2.0
#include <cx/erased_local_callback.hpp>
struct Record {};
struct BadResult { int operator()(int,int,Record&) noexcept { return 42; } };
int main() {
    BadResult value{};
    cx::rt::erased_local_callback<Record> callback;
    return callback.emplace(cx::rt::move(value)) ? 42 : 1;
}
