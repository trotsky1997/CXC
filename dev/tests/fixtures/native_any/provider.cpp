// SPDX-License-Identifier: Apache-2.0
#include "payload.hpp"

namespace { struct Private { int value; }; }
std::any transferred() { return Payload{17}; }
std::any hidden() { return Private{19}; }
int value_in_provider(const std::any& a) {
    if (auto* local = std::any_cast<Private>(&a)) return local->value;
    return std::any_cast<const Payload&>(a).value;
}
void wrong_type(const std::any& a) { (void)std::any_cast<int>(a); }
