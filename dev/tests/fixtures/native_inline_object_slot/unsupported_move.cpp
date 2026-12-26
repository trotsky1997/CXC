// SPDX-License-Identifier: Apache-2.0
#include <cx/inline_object_slot.hpp>
struct ThrowMove {
    ThrowMove() noexcept {}
    ThrowMove(ThrowMove&&) noexcept(false) {}
    ~ThrowMove() noexcept {}
};
int main() {
    cx::rt::inline_object_slot<ThrowMove> wrong;
    return wrong.occupied() ? 42 : 1;
}
