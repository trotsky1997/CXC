#include "string_locale_calls.hpp"

#include <cassert>
#include <cstdint>
#include <vector>

namespace cxc { namespace interpret {
namespace {

void put(Memory& memory, Address address, const std::vector<std::uint8_t>& bytes) {
    auto result = memory.write_bytes(address, bytes);
    assert(result && result.value());
}

std::uint8_t get(Memory& memory, Address base, std::size_t offset) {
    auto address = memory.advance(base, static_cast<std::int64_t>(offset));
    assert(address);
    auto value = memory.load(address.value(), lowir::TypeKind::U8);
    assert(value);
    return static_cast<std::uint8_t>(value.value().bits & 0xffu);
}

} // namespace

// The repository's unit runner can call this entry point without relying on
// the host process locale.
void string_locale_calls_unit() {
    Memory memory;
    auto left = memory.allocate(8);
    auto right = memory.allocate(8);
    auto output = memory.allocate(8);
    assert(left && right && output);

    put(memory, left.value(), {0x7f, 0x80, 0x00});
    put(memory, right.value(), {0x7f, 0x81, 0x00});
    auto comparison = string_strcoll(memory, left.value(), right.value());
    assert(comparison && comparison.value() < 0);

    auto required = string_strxfrm(memory, output.value(), left.value(), 8);
    assert(required && required.value() == 2);
    assert(get(memory, output.value(), 0) == 0x7f);
    assert(get(memory, output.value(), 1) == 0x80);
    assert(get(memory, output.value(), 2) == 0);

    auto truncated = string_strxfrm(memory, output.value(), left.value(), 2);
    assert(truncated && truncated.value() == 2);
    assert(get(memory, output.value(), 0) == 0x7f);
    assert(get(memory, output.value(), 1) == 0);

    // A zero size must not inspect or modify the destination address.
    auto no_copy = string_strxfrm(memory, Address{}, left.value(), 0);
    assert(no_copy && no_copy.value() == 2);

    put(memory, right.value(), {0x7f, 0x80, 0x00});
    comparison = string_strcoll(memory, left.value(), right.value());
    assert(comparison && comparison.value() == 0);
}

} } // namespace cxc::interpret
