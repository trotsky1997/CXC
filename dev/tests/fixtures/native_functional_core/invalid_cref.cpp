// SPDX-License-Identifier: Apache-2.0
#include <cx/functional_core.hpp>
int main() {
    auto invalid = cx::rt::cref(42);
    return invalid.get();
}
