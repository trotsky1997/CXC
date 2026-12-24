#include "wide_bounded_string_calls.hpp"

#include <cassert>
#include <gtest/gtest.h>
#include <cstdint>

namespace cxc::interpret {
namespace {

void put16(Memory& memory, Address at, std::uint16_t value) {
    assert(memory.store(at, Scalar{value, lowir::TypeKind::U16}));
}

void bounded_wide_string_calls_unit() {
    Memory memory;
    auto source = memory.allocate(12);
    auto destination = memory.allocate(16);
    auto other = memory.allocate(8);
    assert(source && destination && other);

    put16(memory, *source, 'A');
    put16(memory, *memory.advance(*source, 2), 'B');
    put16(memory, *memory.advance(*source, 4), 0);
    put16(memory, *other, 'A');
    put16(memory, *memory.advance(*other, 2), 'C');
    put16(memory, *memory.advance(*other, 4), 0);

    auto length = wide_bounded_length(memory, *source, 3, 2);
    assert(length && *length == 2);
    auto unterminated = wide_bounded_length(memory, *source, 2, 2);
    assert(unterminated && *unterminated == 2);
    auto ordering = wide_bounded_compare(memory, *source, *other, 2, 2);
    assert(ordering && *ordering < 0);
    auto equal_prefix = wide_bounded_compare(memory, *source, *other, 1, 2);
    assert(equal_prefix && *equal_prefix == 0);

    auto copied = wide_bounded_copy(memory, *destination, *source, 4, 2);
    assert(copied && copied->allocation == destination->allocation && copied->offset == destination->offset);
    for (std::size_t i = 0; i < 4; ++i) {
        auto value = memory.load(*memory.advance(*destination,
                                  static_cast<std::int64_t>(i * 2)),
                                 lowir::TypeKind::U16);
        assert(value);
        assert(value->bits == (i == 0 ? 'A' : i == 1 ? 'B' : 0));
    }

    auto no_touch = wide_bounded_copy(memory, *destination, Address{}, 0, 2);
    assert(no_touch && no_touch->allocation == destination->allocation && no_touch->offset == destination->offset);
}

} // namespace
} // namespace cxc::interpret
