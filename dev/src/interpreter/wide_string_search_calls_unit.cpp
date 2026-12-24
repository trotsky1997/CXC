#include "wide_string_search_calls.hpp"

#include <cassert>
#include <gtest/gtest.h>
#include <cstdint>
#include <initializer_list>
#include <vector>

using namespace cxc::interpret;

namespace {

Address make_wide(Memory& memory, std::initializer_list<std::uint32_t> units,
                  unsigned bytes) {
    std::vector<std::uint8_t> data;
    for (auto unit : units)
        for (unsigned j = 0; j < bytes; ++j)
            data.push_back(static_cast<std::uint8_t>(unit >> (8 * j)));
    auto address = memory.allocate(data.size());
    assert(address);
    auto written = memory.write_bytes(*address, data);
    assert(written);
    return *address;
}

// Write through a returned pointer and inspect the expected source position.
void check_offset(Memory& memory, Address result, Address source,
                  unsigned index, unsigned bytes) {
    auto expected = memory.advance(source, static_cast<std::int64_t>(index) * bytes);
    assert(expected);
    std::vector<std::uint8_t> marker(bytes, 0);
    marker[0] = 0x5a;
    auto written = memory.write_bytes(result, marker);
    assert(written);
    auto value = memory.load(*expected, bytes == 2 ? lowir::TypeKind::U16
                                                   : lowir::TypeKind::U32);
    assert(value && value->bits == 0x5a);
}

void check_null(Memory& memory, Address result) {
    auto value = memory.load(result, lowir::TypeKind::U16);
    assert(!value);
}

void test_width(unsigned bytes) {
    Memory memory;
    auto source = make_wide(memory, {'a', 'b', 'a', 'b', 'a', 0}, bytes);
    auto needle = make_wide(memory, {'a', 'b', 'a', 0}, bytes);
    auto empty = make_wide(memory, {0}, bytes);
    auto missing = make_wide(memory, {'b', 'b', 0}, bytes);

    auto last = wide_wcsrchr(memory, source, 'a', bytes);
    assert(last);
    check_offset(memory, *last, source, 4, bytes);

    auto first = wide_wcsstr(memory, source, needle, bytes);
    assert(first);
    check_offset(memory, *first, source, 0, bytes);

    auto middle = wide_wcsstr(memory, source, needle, bytes);
    assert(middle);
    check_offset(memory, *middle, source, 2, bytes);

    auto nul = wide_wcsrchr(memory, source, 0, bytes);
    assert(nul);
    check_offset(memory, *nul, source, 5, bytes);

    auto no_character = wide_wcsrchr(memory, source, 'q', bytes);
    assert(no_character);
    check_null(memory, *no_character);
    auto no_substring = wide_wcsstr(memory, source, missing, bytes);
    assert(no_substring);
    check_null(memory, *no_substring);

    auto empty_match = wide_wcsstr(memory, source, empty, bytes);
    assert(empty_match);
    check_offset(memory, *empty_match, source, 0, bytes);
    auto empty_nul = wide_wcsrchr(memory, empty, 0, bytes);
    assert(empty_nul);
    check_offset(memory, *empty_nul, empty, 0, bytes);
}

void test_invalid() {
    Memory memory;
    auto good = make_wide(memory, {'x', 0}, 2);
    auto empty = make_wide(memory, {0}, 2);
    auto unterminated = make_wide(memory, {'x', 'x'}, 2);
    assert(!wide_wcsrchr(memory, unterminated, 'x', 2));
    assert(!wide_wcsrchr(memory, unterminated, 0, 2));
    assert(!wide_wcsstr(memory, unterminated, empty, 2));
    assert(!wide_wcsstr(memory, good, unterminated, 2));
    assert(!wide_wcsrchr(memory, good, 0x10000, 2));
    assert(!wide_wcsrchr(memory, good, 'x', 1));
    assert(!wide_wcsstr(memory, good, empty, 3));
    auto released = memory.release(good);
    assert(released);
    assert(!wide_wcsrchr(memory, good, 'x', 2));
    assert(!wide_wcsstr(memory, good, empty, 2));
    assert(!wide_wcsstr(memory, empty, good, 2));
}

void test_wide_values() {
    Memory memory;
    auto source = make_wide(memory, {0x10000, 0x12345678, 0x10000, 0}, 4);
    auto needle = make_wide(memory, {0x12345678, 0}, 4);
    auto last = wide_wcsrchr(memory, source, 0x10000, 4);
    assert(last);
    check_offset(memory, *last, source, 2, 4);
    auto found = wide_wcsstr(memory, source, needle, 4);
    assert(found);
    check_offset(memory, *found, source, 1, 4);
}

} // namespace

TEST(FeatureWave29, wide_string_search_calls) {
    test_width(2);
    test_width(4);
    test_invalid();
    test_wide_values();
}
