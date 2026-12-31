// SPDX-License-Identifier: Apache-2.0
#include <cx/owned_callable_core.hpp>
struct Big {
    unsigned char bytes[65];
    bool operator()() const noexcept { return true; }
};
int main() {
    Big input{};
    cx::rt::owned_callable<Big> owner(cx::rt::move(input));
    return owner.active() ? 42 : 1;
}
