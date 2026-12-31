// SPDX-License-Identifier: Apache-2.0
#include <new>
#include <cstdint>

struct alignas(64) Item {
    int value;
    explicit Item(int x) : value(x) {}
};

int main() {
    alignas(Item) unsigned char storage[sizeof(Item)];
    Item* object = new (storage) Item(42);
    if (reinterpret_cast<std::uintptr_t>(object) % alignof(Item) != 0) return 1;
    int result = object->value;
    object->~Item();
    return result;
}
