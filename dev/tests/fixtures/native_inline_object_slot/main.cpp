// SPDX-License-Identifier: Apache-2.0
#include <cx/inline_object_slot.hpp>
#include <cstdint>

struct alignas(16) Tracked {
    int* constructions;
    int* moves;
    int* destructions;
    int* releases;
    int value;
    bool owns;
    Tracked(int n,int* c,int* m,int* d,int* r) noexcept
        : constructions(c), moves(m), destructions(d), releases(r),
          value(n), owns(true) { ++*constructions; }
    Tracked(const Tracked&) = delete;
    Tracked& operator=(const Tracked&) = delete;
    Tracked(Tracked&& other) noexcept
        : constructions(other.constructions), moves(other.moves),
          destructions(other.destructions), releases(other.releases),
          value(other.value), owns(other.owns) {
        ++*moves;
        other.owns = false;
    }
    ~Tracked() noexcept {
        ++*destructions;
        if (owns) ++*releases;
    }
};

struct alignas(16) Boundary {
    unsigned char bytes[64];
    explicit Boundary(unsigned char mark) noexcept : bytes{} { bytes[63] = mark; }
    Boundary(Boundary&&) noexcept = default;
    ~Boundary() noexcept = default;
};

using cx::rt::inline_object_slot;
static_assert(sizeof(Tracked) <= 64 && alignof(Tracked) == 16);
static_assert(sizeof(Boundary) == 64 && alignof(Boundary) == 16);

int main() {
    int constructed = 0;
    int moved = 0;
    int destroyed = 0;
    int released = 0;
    {
        inline_object_slot<Tracked> first;
        inline_object_slot<Tracked> second;
        if (first.occupied() || first.get() != nullptr || second.occupied()) return 1;
        if (!first.emplace(42,&constructed,&moved,&destroyed,&released) ||
            !first.occupied() || first.get() == nullptr ||
            first.get()->value != 42 || constructed != 1 || moved != 0) return 2;

        // Check physical alignment of the exact pointer returned by new,
        // and ensure repeated construction makes no object or replacement.
        if (reinterpret_cast<std::uintptr_t>(first.get()) % 16u != 0 ||
            first.emplace(7,&constructed,&moved,&destroyed,&released) ||
            first.get()->value != 42 || constructed != 1) return 3;
        if (first.transfer_from(first) || first.transfer_from(second) ||
            moved != 0 || destroyed != 0) return 4;

        if (!second.transfer_from(first) || first.occupied() || first.get() != nullptr ||
            !second.occupied() || second.get()->value != 42 ||
            reinterpret_cast<std::uintptr_t>(second.get()) % 16u != 0 ||
            moved != 1 || destroyed != 1 || released != 0) return 5;
        if (second.transfer_from(first) || first.transfer_from(first) ||
            moved != 1 || destroyed != 1) return 6;

        second.reset();
        second.reset();
        if (second.occupied() || second.get() != nullptr ||
            destroyed != 2 || released != 1) return 7;
        if (!first.emplace(17,&constructed,&moved,&destroyed,&released) ||
            first.get()->value != 17 || constructed != 2 ||
            destroyed != 2 || released != 1) return 8;
        const inline_object_slot<Tracked>& observed = first;
        if (observed.get() == nullptr || observed.get()->value != 17) return 9;
        // Only the still-active object's destructor must execute at scope exit.
    }
    if (constructed != 2 || moved != 1 || destroyed != 3 || released != 2) return 10;

    inline_object_slot<Boundary> full;
    if (!full.emplace(static_cast<unsigned char>(42)) ||
        reinterpret_cast<std::uintptr_t>(full.get()) % 16u != 0 ||
        full.get()->bytes[0] != 0 || full.get()->bytes[63] != 42) return 11;
    full.reset();
    if (full.occupied() || full.get() != nullptr) return 12;
    return 42;
}
