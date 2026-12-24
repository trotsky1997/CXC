#include "string_view_slice_calls.hpp"

#include <array>
#include <cassert>
#include <gtest/gtest.h>
#include <cstdint>

using namespace cxc::interpret;

// Standalone source-only unit test entry. The parent build may register this
// file as a separate test executable.
TEST(StringViewSlice, OwnedMemory) {
    Memory memory;
    const std::array<std::uint8_t, 5> bytes{{'a', 0, 'b', 0, 'c'}};
    auto allocation = memory.allocate(bytes.size());
    assert(allocation);
    auto written = memory.write_bytes(*allocation, bytes);
    assert(written);
    const StringViewSlice whole{*allocation, bytes.size()};

    // Embedded NUL remains searchable and comparable.
    auto needle = string_view_slice(memory, whole, 1, 2);
    assert(needle);
    auto found = string_view_find(memory, whole, *needle);
    assert(found && found->has_value() && **found == 1);
    auto prefix = string_view_slice(memory, whole, 0, 3);
    assert(prefix);
    auto same = string_view_compare(memory, *prefix, whole, 3);
    assert(same && *same == 0);
    auto tail = string_view_slice(memory, whole, 4, 1);
    assert(tail);
    auto order = string_view_compare(memory, *needle, *tail, 2);
    assert(order && *order < 0);
    auto absent = string_view_find(memory, *tail, *needle);
    assert(absent && !absent->has_value());

    // Empty views do not require a readable address.
    const StringViewSlice empty{};
    auto empty_slice = string_view_slice(memory, empty, 0, 0);
    assert(empty_slice && empty_slice->size == 0);
    auto empty_match = string_view_find(memory, whole, empty);
    assert(empty_match && empty_match->has_value() && **empty_match == 0);
    auto empty_compare = string_view_compare(memory, empty, empty, 0);
    assert(empty_compare && *empty_compare == 0);
    auto end = string_view_slice(memory, whole, whole.size, 0);
    assert(end && end->size == 0);

    auto invalid = string_view_slice(memory, whole, whole.size, 1);
    assert(!invalid && invalid.error.code == ErrorCode::bounds);
    auto past_end = string_view_slice(memory, whole, whole.size + 1, 0);
    assert(!past_end && past_end.error.code == ErrorCode::bounds);
    auto released = memory.release(*allocation);
    assert(released);
    auto stale = string_view_compare(memory, whole, whole, 1);
    assert(!stale);
}
