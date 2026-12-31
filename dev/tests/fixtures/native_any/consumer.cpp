// SPDX-License-Identifier: Apache-2.0
#include "payload.hpp"
#include <cstdint>
#include <utility>

namespace {
struct Private { int value; };
struct MoveOnly {
    MoveOnly() = default;
    MoveOnly(const MoveOnly&) = delete;
    MoveOnly(MoveOnly&&) = default;
};
struct DeletedDestructor { ~DeletedDestructor() = delete; };
struct alignas(128) Aligned {
    static inline int live = 0;
    static inline bool refuse = false;
    int value;
    explicit Aligned(int n) : value(n) {
        if (refuse) throw 13;
        ++live;
    }
    Aligned(const Aligned& other) : Aligned(other.value) {}
    ~Aligned() { --live; }
};
}

static_assert(__cpp_lib_any >= 201606L);
static_assert(!std::is_constructible_v<std::any, MoveOnly>);
static_assert(!std::is_constructible_v<std::any, std::in_place_type_t<MoveOnly>>);
static_assert(!std::is_constructible_v<std::any, DeletedDestructor>);
static_assert(std::is_same_v<decltype(std::any_cast<Payload>(std::declval<const std::any*>())), const Payload*>);

int main() {
    using std::any_cast;
    std::any a = transferred();
    const auto& read = a;
    if (!any_cast<const Payload>(&read) || any_cast<Payload&>(a).value != 17) return 1;
    if (any_cast<long>(&a) || any_cast<Payload>(static_cast<std::any*>(nullptr))) return 2;
    if (any_cast<Payload[1]>(&a) || any_cast<void>(&a)) return 3;
    auto foreign = hidden();
    if (any_cast<Private>(&foreign) || value_in_provider(foreign) != 19) return 4;
#if defined(__cpp_rtti)
    if (a.type() != typeid(Payload) || std::any{}.type() != typeid(void)) return 5;
#endif
    std::any b = a;
    any_cast<Payload&>(b).value = 42;
    if (value_in_provider(a) != 17 || value_in_provider(b) != 42) return 6;
    b = std::move(b);
    b = b;
    if (any_cast<Payload>(std::move(b)).value != 42) return 7;
    try { wrong_type(read); return 8; }
    catch (const std::bad_any_cast& e) { if (!e.what()[0]) return 9; }
    {
        auto aligned = std::make_any<Aligned>(3);
        auto clone = aligned;
        auto* original = any_cast<Aligned>(&aligned);
        auto* copied = any_cast<Aligned>(&clone);
        if (!original || !copied || original == copied || Aligned::live != 2) return 10;
        if (reinterpret_cast<std::uintptr_t>(original) % alignof(Aligned) ||
            reinterpret_cast<std::uintptr_t>(copied) % alignof(Aligned)) return 11;
        Aligned::refuse = true;
        try { a = clone; return 12; } catch (int n) { if (n != 13) return 13; }
        if (value_in_provider(a) != 17 || Aligned::live != 2) return 14;
        try { clone.emplace<Aligned>(5); return 15; } catch (int n) { if (n != 13) return 16; }
        if (clone.has_value() || Aligned::live != 1) return 17;
    }
    return Aligned::live == 0 ? 42 : 18;
}
