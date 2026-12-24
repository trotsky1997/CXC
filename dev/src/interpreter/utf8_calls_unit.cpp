#include "utf8_calls.hpp"

#include <array>
#include <cassert>

namespace cxc { namespace interpret {
namespace {

void test_split_multibyte() {
    Memory memory;
    auto storage = memory.allocate(3);
    assert(storage);
    const std::array<std::uint8_t, 3> bytes{0xe2, 0x82, 0xac};
    auto written = memory.write_bytes(*storage, bytes);
    assert(written && *written);

    for (std::size_t budget = 0; budget < 3; ++budget) {
        auto decoded = utf8_decode(memory, *storage, budget);
        assert(decoded && decoded->status == Utf8Status::incomplete);
        assert(decoded->bytes == 0);
    }
    auto decoded = utf8_decode(memory, *storage, 3);
    assert(decoded && decoded->status == Utf8Status::scalar);
    assert(decoded->scalar == 0x20acu && decoded->bytes == 3);

    // A truncated prefix needs more budget before memory is accessed.
    auto short_storage = memory.allocate(1);
    assert(short_storage);
    const std::array<std::uint8_t, 1> prefix{0xe2};
    auto short_write = memory.write_bytes(*short_storage, prefix);
    assert(short_write && *short_write);
    auto incomplete = utf8_decode(memory, *short_storage, 1);
    assert(incomplete && incomplete->status == Utf8Status::incomplete);
    auto bounds = utf8_decode(memory, *short_storage, 2);
    assert(!bounds);
}

void test_supplementary_scalar() {
    Memory memory;
    auto storage = memory.allocate(5);
    assert(storage);
    auto encoded = utf8_encode(memory, *storage, 0x1f642u, 4);
    assert(encoded && *encoded == 4);
    const std::array<std::uint8_t, 4> expected{0xf0, 0x9f, 0x99, 0x82};
    for (std::size_t i = 0; i < expected.size(); ++i) {
        auto address = memory.advance(*storage, static_cast<std::int64_t>(i));
        assert(address);
        auto byte = memory.load(*address, lowir::TypeKind::U8);
        assert(byte && byte->bits == expected[i]);
    }
    for (std::size_t budget = 1; budget < 4; ++budget) {
        auto decoded = utf8_decode(memory, *storage, budget);
        assert(decoded && decoded->status == Utf8Status::incomplete);
    }
    auto decoded = utf8_decode(memory, *storage, 4);
    assert(decoded && decoded->status == Utf8Status::scalar);
    assert(decoded->scalar == 0x1f642u && decoded->bytes == 4);

    auto nul_address = memory.advance(*storage, 4);
    assert(nul_address);
    auto nul_write = utf8_encode(memory, *nul_address, 0, 1);
    assert(nul_write && *nul_write == 1);
    auto nul = utf8_decode(memory, *nul_address, 1);
    assert(nul && nul->status == Utf8Status::nul && nul->bytes == 1);
    auto limited = utf8_find_nul(memory, *storage, 4);
    assert(limited && !limited->found && limited->bytes == 4);
    auto found = utf8_find_nul(memory, *storage, 5);
    assert(found && found->found && found->bytes == 4);
}

void test_invalid_and_limits() {
    Memory memory;
    auto storage = memory.allocate(4);
    assert(storage);
    const std::array<std::uint8_t, 4> overlong{0xe0, 0x80, 0x80, 0};
    auto written = memory.write_bytes(*storage, overlong);
    assert(written && *written);
    auto invalid = utf8_decode(memory, *storage, 2);
    assert(invalid && invalid->status == Utf8Status::invalid && invalid->bytes == 0);
    auto surrogate = utf8_encode(memory, *storage, 0xd800u, 4);
    auto too_large = utf8_encode(memory, *storage, 0x110000u, 4);
    auto short_budget = utf8_encode(memory, *storage, 0x1f642u, 3);
    assert(!surrogate && !too_large && !short_budget);
    auto unchanged = utf8_decode(memory, *storage, 4);
    assert(unchanged && unchanged->status == Utf8Status::invalid);

    const std::array<std::uint8_t, 4> out_of_range{0xf4, 0x90, 0x80, 0x80};
    auto replacement = memory.write_bytes(*storage, out_of_range);
    assert(replacement && *replacement);
    auto invalid_high = utf8_decode(memory, *storage, 4);
    assert(invalid_high && invalid_high->status == Utf8Status::invalid);
    auto no_nul = utf8_find_nul(memory, *storage, 4);
    assert(no_nul && !no_nul->found && no_nul->bytes == 4);
}

} // namespace
} } // namespace cxc::interpret

int main() {
    cxc::interpret::test_split_multibyte();
    cxc::interpret::test_supplementary_scalar();
    cxc::interpret::test_invalid_and_limits();
    return 0;
}
