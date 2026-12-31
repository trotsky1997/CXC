// SPDX-License-Identifier: Apache-2.0
#include <cx/inline_object_slot.hpp>
struct TooBig { unsigned char storage[65]; };
int main() {
    cx::rt::inline_object_slot<TooBig> wrong;
    return wrong.occupied() ? 42 : 1;
}
