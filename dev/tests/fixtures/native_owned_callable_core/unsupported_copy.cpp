// SPDX-License-Identifier: Apache-2.0
#include <cx/owned_callable_core.hpp>
struct Callback {
    bool operator()() const noexcept { return true; }
};
int main() {
    Callback value{};
    cx::rt::owned_callable<Callback> first(cx::rt::move(value));
    cx::rt::owned_callable<Callback> other(first);
    return other.active() ? 42 : 1;
}
