#include "numeric_scan_calls.hpp"

#include <cassert>
#include <cstdint>
#include <span>

namespace cxc { namespace interpret { namespace {

void write_text(Memory& memory, Address address, const char* text, std::size_t size) {
    const auto bytes = std::span<const std::uint8_t>(
        reinterpret_cast<const std::uint8_t*>(text), size);
    assert(memory.write_bytes(address, bytes).has_value());
}

void numeric_scan_calls_unit() {
    Memory memory;
    auto text = memory.allocate(16);
    assert(text.has_value());

    // A sign, base prefix, and trailing byte are handled by the shared bounded
    // integer conversion helper; end points to the first unconsumed byte.
    write_text(memory, text.value(), "-0x2a!", 7);
    auto signed_result = number_strtoimax(memory, text.value(), 0, 64);
    assert(signed_result.has_value());
    assert(signed_result.value().status == NumberParseStatus::ok);
    assert(signed_result.value().bits == UINT64_C(0xffffffffffffffd6));
    auto signed_end = memory.advance(text.value(), 5);
    assert(signed_end.has_value());
    assert(signed_result.value().end == signed_end.value());

    // Unsigned conversion accepts a leading minus and applies it modulo the
    // selected target width, as the underlying strtoull helper does.
    write_text(memory, text.value(), "-17x", 5);
    auto unsigned_result = number_strtoumax(memory, text.value(), 10, 8);
    assert(unsigned_result.has_value());
    assert(unsigned_result.value().status == NumberParseStatus::ok);
    assert(unsigned_result.value().bits == 239);
    auto unsigned_end = memory.advance(text.value(), 3);
    assert(unsigned_end.has_value());
    assert(unsigned_result.value().end == unsigned_end.value());

    auto invalid_base = number_strtoumax(memory, text.value(), 1, 64);
    assert(invalid_base.has_value());
    assert(invalid_base.value().status == NumberParseStatus::invalid_base);
    assert(invalid_base.value().end == text.value());

    auto narrow_signed = number_strtoimax(memory, text.value(), 10, 8);
    assert(narrow_signed.has_value());
    assert(narrow_signed.value().status == NumberParseStatus::out_of_range);
    assert(narrow_signed.value().bits == 127);
    auto narrow_end = memory.advance(text.value(), 2);
    assert(narrow_end.has_value());
    assert(narrow_signed.value().end == narrow_end.value());
}

} } } // namespace cxc::interpret
