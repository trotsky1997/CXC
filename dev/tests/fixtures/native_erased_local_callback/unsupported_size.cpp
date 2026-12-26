// SPDX-License-Identifier: Apache-2.0
#include <cx/erased_local_callback.hpp>
struct Record {};
struct TooBig {
    unsigned char bytes[65];
    bool operator()(int,int,Record&) noexcept { return true; }
};
int main() {
    TooBig value{};
    cx::rt::erased_local_callback<Record> callback;
    return callback.emplace(cx::rt::move(value)) ? 42 : 1;
}
