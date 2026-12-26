// SPDX-License-Identifier: Apache-2.0
#include <cx/utility_core.hpp>

// Like the supported forward contract, the rvalue overload must not
// manufacture a mutable lvalue reference from a temporary.
int main() {
    int& ref = cx::rt::forward<int&>(42);
    return ref;
}
