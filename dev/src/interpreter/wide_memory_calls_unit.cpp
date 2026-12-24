#include "wide_memory_calls.hpp"
#include <array>
#include <cstdlib>
#include <limits>

namespace {
using namespace cxc::interpret;

void require(bool condition) {
    if (!condition) std::abort();
}

Address offset(Memory& memory, Address base, std::int64_t bytes) {
    auto result = memory.advance(base, bytes);
    require(static_cast<bool>(result));
    return *result;
}

void expect_bytes(Memory& memory, Address base, const std::array<std::uint8_t, 8>& expected) {
    for (std::size_t i = 0; i < expected.size(); ++i) {
        auto value = memory.load(offset(memory, base, static_cast<std::int64_t>(i)),
                                 cxc::lowir::TypeKind::U8);
        require(static_cast<bool>(value));
        require(value->bits == expected[i]);
    }
}

void test_wide_memory_calls() {
    Memory memory;
    auto allocation = memory.allocate(8);
    auto other = memory.allocate(8);
    require(static_cast<bool>(allocation) && static_cast<bool>(other));
    Address a = *allocation, b = *other;
    const std::array<std::uint8_t, 8> initial{{1, 0, 2, 0, 3, 0, 4, 0}};
    require(static_cast<bool>(memory.write_bytes(a, initial)));
    auto copied = wide_memory_copy(memory, b, a, 4, 2);
    require(static_cast<bool>(copied));
    expect_bytes(memory, b, initial);
    auto equal = wide_memory_compare(memory, a, b, 4, 2);
    require(static_cast<bool>(equal) && *equal == 0);
    auto found = wide_memory_find(memory, a, 3, 4, 2);
    require(static_cast<bool>(found));
    auto found_value = memory.load(*found, cxc::lowir::TypeKind::U16);
    require(static_cast<bool>(found_value) && found_value->bits == 3);
    auto absent = wide_memory_find(memory, a, 3, 2, 2);
    require(static_cast<bool>(absent));
    // A null address cannot be loaded.
    require(!memory.load(*absent, cxc::lowir::TypeKind::U16));
    auto filled = wide_memory_set(memory, b, 0x12345678u, 2, 4);
    require(static_cast<bool>(filled));
    expect_bytes(memory, b, {{0x78, 0x56, 0x34, 0x12, 0x78, 0x56, 0x34, 0x12}});
    auto less = wide_memory_compare(memory, a, b, 1, 4);
    require(static_cast<bool>(less) && *less < 0);
    auto greater = wide_memory_compare(memory, b, a, 1, 4);
    require(static_cast<bool>(greater) && *greater > 0);
    auto moved = wide_memory_move(memory, offset(memory, a, 2), a, 3, 2);
    require(static_cast<bool>(moved));
    expect_bytes(memory, a, {{1, 0, 1, 0, 2, 0, 3, 0}});
    moved = wide_memory_move(memory, a, offset(memory, a, 2), 3, 2);
    require(static_cast<bool>(moved));
    expect_bytes(memory, a, {{1, 0, 2, 0, 3, 0, 3, 0}});
    auto narrowed = wide_memory_set(memory, b, 0x10042u, 1, 2);
    require(static_cast<bool>(narrowed));
    auto narrow_value = memory.load(b, cxc::lowir::TypeKind::U16);
    require(static_cast<bool>(narrow_value) && narrow_value->bits == 0x42);
    require(static_cast<bool>(wide_memory_copy(memory, Address{}, Address{}, 0, 2)));
    require(static_cast<bool>(wide_memory_move(memory, Address{}, Address{}, 0, 4)));
    require(static_cast<bool>(wide_memory_set(memory, Address{}, 0, 0, 2)));
    auto empty = wide_memory_compare(memory, Address{}, Address{}, 0, 4);
    require(static_cast<bool>(empty) && *empty == 0);
    require(static_cast<bool>(wide_memory_find(memory, Address{}, 0, 0, 2)));
    require(!wide_memory_set(memory, b, 0, 0, 3));
    require(!wide_memory_copy(memory, b, a, std::numeric_limits<std::size_t>::max(), 4));
    require(!wide_memory_copy(memory, b, a, 5, 2));
    require(!wide_memory_set(memory, b, 0, 5, 2));
    require(!wide_memory_compare(memory, a, b, 5, 2));
    auto fresh = memory.allocate(2);
    require(static_cast<bool>(fresh));
    require(!wide_memory_find(memory, *fresh, 0, 1, 2));
}
}

int main() {
    test_wide_memory_calls();
}
