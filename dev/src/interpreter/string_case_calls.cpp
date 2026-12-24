#include "string_case_calls.hpp"

#include <cstdint>
#include <limits>

namespace cxc { namespace interpret {
namespace {

std::uint8_t fold_ascii(std::uint8_t byte) noexcept {
    if (byte >= static_cast<std::uint8_t>('A') &&
        byte <= static_cast<std::uint8_t>('Z')) {
        return static_cast<std::uint8_t>(byte + ('a' - 'A'));
    }
    return byte;
}

Result<std::uint8_t> read_byte(Memory& memory, Address base,
                               std::size_t offset) {
    if (offset > static_cast<std::size_t>(std::numeric_limits<std::int64_t>::max())) {
        return Result<std::uint8_t>::failure(ErrorCode::overflow,
                                             "string offset is too large");
    }
    auto address = memory.advance(base, static_cast<std::int64_t>(offset));
    if (!address) return Result<std::uint8_t>::failure(address.error);
    auto scalar = memory.load(*address, lowir::TypeKind::U8);
    if (!scalar) return Result<std::uint8_t>::failure(scalar.error);
    return Result<std::uint8_t>::success(
        static_cast<std::uint8_t>(scalar->bits & 0xffu));
}

Result<int> compare(Memory& memory, Address left, Address right,
                    std::size_t count) {
    for (std::size_t i = 0; i < count; ++i) {
        auto a = read_byte(memory, left, i);
        if (!a) return Result<int>::failure(a.error);
        auto b = read_byte(memory, right, i);
        if (!b) return Result<int>::failure(b.error);

        const std::uint8_t folded_a = fold_ascii(*a);
        const std::uint8_t folded_b = fold_ascii(*b);
        if (folded_a < folded_b) return Result<int>::success(-1);
        if (folded_a > folded_b) return Result<int>::success(1);
        if (folded_a == 0) return Result<int>::success(0);
    }
    return Result<int>::success(0);
}

} // namespace

Result<int> string_strcasecmp(Memory& memory, Address left, Address right) {
    return compare(memory, left, right, memory.byte_limit());
}

Result<int> string_strncasecmp(Memory& memory, Address left, Address right,
                               std::size_t count) {
    if (count == 0) return Result<int>::success(0);
    const std::size_t bounded_count = count < memory.byte_limit()
        ? count : memory.byte_limit();
    return compare(memory, left, right, bounded_count);
}

} } // namespace cxc::interpret
