// SPDX-License-Identifier: Apache-2.0
#include <cx/inline_object_slot.hpp>
struct alignas(32) TooAligned { unsigned char storage[32]; };
int main() {
    cx::rt::inline_object_slot<TooAligned> wrong;
    return wrong.occupied() ? 42 : 1;
}
