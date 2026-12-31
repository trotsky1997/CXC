// SPDX-License-Identifier: Apache-2.0
#include <cx/owned_callable_core.hpp>
struct alignas(32) Aligned {
    unsigned char value;
    bool operator()() const noexcept { return true; }
};
int main() {
    Aligned value{};
    cx::rt::owned_callable<Aligned> owner(cx::rt::move(value));
    return owner.active() ? 42 : 1;
}
