#include "string_locale_calls.hpp"

#include <cstdint>
#include <limits>
#include <vector>

namespace cxc { namespace interpret {
namespace {

Result<Address> byte_address(Memory& memory, Address base, std::size_t offset) {
    if (offset > static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max())) {
        return Result<Address>::failure(ErrorCode::overflow, "String offset exceeds address displacement range");
    }
    return memory.advance(base, static_cast<std::int64_t>(offset));
}

// Read through the caller's symbolic memory as unsigned bytes.
Result<std::uint8_t> read_byte(Memory& memory, Address base, std::size_t offset) {
    auto address = byte_address(memory, base, offset);
    if (!address) return Result<std::uint8_t>::failure(address.error);
    auto scalar = memory.load(*address, lowir::TypeKind::U8);
    if (!scalar) return Result<std::uint8_t>::failure(scalar.error);
    return Result<std::uint8_t>::success(static_cast<std::uint8_t>(scalar->bits & 0xffu));
}

Result<std::size_t> string_length(Memory& memory, Address source) {
    const std::size_t limit = memory.byte_limit();
    for (std::size_t i = 0; i < limit; ++i) {
        auto byte = read_byte(memory, source, i);
        if (!byte) return Result<std::size_t>::failure(byte.error);
        if (*byte == 0) return Result<std::size_t>::success(i);
    }
    return Result<std::size_t>::failure(ErrorCode::bounds, "String has no terminator within the memory scan bound");
}

} // namespace

Result<int> string_strcoll(Memory& memory, Address left, Address right) {
    // Validate both strings even when their first bytes differ.
    auto left_length = string_length(memory, left);
    if (!left_length) return Result<int>::failure(left_length.error);
    auto right_length = string_length(memory, right);
    if (!right_length) return Result<int>::failure(right_length.error);

    const std::size_t common = *left_length < *right_length ? *left_length : *right_length;
    for (std::size_t i = 0; i < common; ++i) {
        auto a = read_byte(memory, left, i);
        if (!a) return Result<int>::failure(a.error);
        auto b = read_byte(memory, right, i);
        if (!b) return Result<int>::failure(b.error);
        if (*a < *b) return Result<int>::success(-1);
        if (*a > *b) return Result<int>::success(1);
    }
    if (*left_length < *right_length) return Result<int>::success(-1);
    if (*left_length > *right_length) return Result<int>::success(1);
    return Result<int>::success(0);
}

Result<std::size_t> string_strxfrm(Memory& memory, Address destination,
                                   Address source, std::size_t size) {
    auto length = string_length(memory, source);
    if (!length) return Result<std::size_t>::failure(length.error);

    // A zero size never accesses or advances the destination.
    if (size == 0) return length;

    const std::size_t copied = *length < size - 1 ? *length : size - 1;
    // Snapshot the key before writing so overlapping symbolic ranges cannot
    // change bytes that are still to be read.
    std::vector<std::uint8_t> key;
    key.reserve(copied);
    for (std::size_t i = 0; i < copied; ++i) {
        auto byte = read_byte(memory, source, i);
        if (!byte) return Result<std::size_t>::failure(byte.error);
        key.push_back(*byte);
    }

    for (std::size_t i = 0; i < copied; ++i) {
        auto address = byte_address(memory, destination, i);
        if (!address) return Result<std::size_t>::failure(address.error);
        auto stored = memory.store(*address, Scalar{lowir::TypeKind::U8, key[i]});
        if (!stored) return Result<std::size_t>::failure(stored.error);
    }
    auto terminator = byte_address(memory, destination, copied);
    if (!terminator) return Result<std::size_t>::failure(terminator.error);
    auto stored = memory.store(*terminator, Scalar{lowir::TypeKind::U8, 0});
    if (!stored) return Result<std::size_t>::failure(stored.error);
    return length;
}

} } // namespace cxc::interpret
