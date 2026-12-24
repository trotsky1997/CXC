#include "memory_ops.hpp"

#include <cstdint>
#include <vector>

namespace cxc { namespace interpret {
namespace {

Result<Address> byte_address(Memory& memory, Address base, std::size_t index) {
    if (index > static_cast<std::size_t>(INT64_MAX))
        return Result<Address>::failure(ErrorCode::overflow, "memory operation offset overflow");
    return memory.advance(base, static_cast<std::int64_t>(index));
}

Result<std::uint8_t> read_byte(Memory& memory, Address address) {
    auto loaded = memory.load(address, lowir::TypeKind::U8);
    if (!loaded) return Result<std::uint8_t>::failure(loaded.error);
    return Result<std::uint8_t>::success(static_cast<std::uint8_t>(loaded->bits & 0xffu));
}

Result<bool> write_byte(Memory& memory, Address address, std::uint8_t value) {
    auto scalar = make_integer(lowir::TypeKind::U8, value);
    if (!scalar) return Result<bool>::failure(scalar.error);
    return memory.store(address, *scalar);
}

Result<std::vector<std::uint8_t>> read_bytes(Memory& memory, Address source,
                                              std::size_t bytes) {
    std::vector<std::uint8_t> buffer;
    try { buffer.reserve(bytes); }
    catch (...) { return Result<std::vector<std::uint8_t>>::failure(ErrorCode::limit, "memory operation buffer allocation failed"); }
    for (std::size_t i = 0; i < bytes; ++i) {
        auto address = byte_address(memory, source, i);
        if (!address) return Result<std::vector<std::uint8_t>>::failure(address.error);
        auto byte = read_byte(memory, *address);
        if (!byte) return Result<std::vector<std::uint8_t>>::failure(byte.error);
        buffer.push_back(*byte);
    }
    return Result<std::vector<std::uint8_t>>::success(std::move(buffer));
}

Result<bool> write_bytes(Memory& memory, Address destination,
                         const std::vector<std::uint8_t>& bytes) {
    for (std::size_t i = 0; i < bytes.size(); ++i) {
        auto address = byte_address(memory, destination, i);
        if (!address) return Result<bool>::failure(address.error);
        auto written = write_byte(memory, *address, bytes[i]);
        if (!written) return written;
    }
    return Result<bool>::success(true);
}

} // namespace

Result<bool> memory_copy(Memory& memory, Address destination, Address source,
                         std::size_t bytes) {
    auto contents = read_bytes(memory, source, bytes);
    if (!contents) return Result<bool>::failure(contents.error);
    return write_bytes(memory, destination, *contents);
}

Result<bool> memory_move(Memory& memory, Address destination, Address source,
                         std::size_t bytes) {
    // Buffer the complete source before the first destination write, preserving
    // memmove semantics even when the ranges overlap.
    return memory_copy(memory, destination, source, bytes);
}

Result<bool> memory_fill(Memory& memory, Address destination, std::uint8_t value,
                         std::size_t bytes) {
    for (std::size_t i = 0; i < bytes; ++i) {
        auto address = byte_address(memory, destination, i);
        if (!address) return Result<bool>::failure(address.error);
        auto written = write_byte(memory, *address, value);
        if (!written) return written;
    }
    return Result<bool>::success(true);
}

Result<int> memory_compare(Memory& memory, Address left, Address right,
                           std::size_t bytes) {
    auto lhs = read_bytes(memory, left, bytes);
    if (!lhs) return Result<int>::failure(lhs.error);
    auto rhs = read_bytes(memory, right, bytes);
    if (!rhs) return Result<int>::failure(rhs.error);
    for (std::size_t i = 0; i < bytes; ++i) {
        if ((*lhs)[i] < (*rhs)[i]) return Result<int>::success(-1);
        if ((*lhs)[i] > (*rhs)[i]) return Result<int>::success(1);
    }
    return Result<int>::success(0);
}

Result<std::size_t> memory_strlen(Memory& memory, Address source,
                                  std::size_t max_bytes) {
    for (std::size_t i = 0; i < max_bytes; ++i) {
        auto address = byte_address(memory, source, i);
        if (!address) return Result<std::size_t>::failure(address.error);
        auto byte = read_byte(memory, *address);
        if (!byte) return Result<std::size_t>::failure(byte.error);
        if (*byte == 0) return Result<std::size_t>::success(i);
    }
    return Result<std::size_t>::failure(ErrorCode::limit, "unterminated string within byte cap");
}

} } // namespace cxc::interpret
