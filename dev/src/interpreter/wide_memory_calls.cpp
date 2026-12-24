#include "wide_memory_calls.hpp"
#include <limits>
#include <vector>

namespace cxc::interpret {
namespace {
using K = lowir::TypeKind;

Result<std::size_t> byte_count(Memory& memory, std::size_t count, unsigned bytes) {
    if (bytes != 2 && bytes != 4)
        return Result<std::size_t>::failure(ErrorCode::type, "wide character must be 16 or 32 bits");
    if (count > memory.byte_limit() / bytes ||
        count > static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max()) / bytes)
        return Result<std::size_t>::failure(ErrorCode::limit, "wide memory count limit");
    return Result<std::size_t>::success(count * bytes);
}

Result<Scalar> load_unit(Memory& memory, Address source, std::size_t index, unsigned bytes) {
    auto at = memory.advance(source, static_cast<std::int64_t>(index * bytes));
    if (!at) return Result<Scalar>::failure(at.error);
    return memory.load(*at, bytes == 2 ? K::U16 : K::U32);
}

Result<Address> transfer(Memory& memory, Address destination, Address source,
                         std::size_t count, unsigned bytes) {
    auto size = byte_count(memory, count, bytes);
    if (!size) return Result<Address>::failure(size.error);
    if (!count) return Result<Address>::success(destination);
    // Read the complete source before writing, preserving overlapping ranges.
    std::vector<std::uint8_t> output;
    output.reserve(*size);
    for (std::size_t i = 0; i < count; ++i) {
        auto value = load_unit(memory, source, i, bytes);
        if (!value) return Result<Address>::failure(value.error);
        for (unsigned j = 0; j < bytes; ++j)
            output.push_back(static_cast<std::uint8_t>(value->bits >> (8 * j)));
    }
    auto written = memory.write_bytes(destination, output);
    if (!written) return Result<Address>::failure(written.error);
    return Result<Address>::success(destination);
}
}

Result<int> wide_memory_compare(Memory& memory, Address left, Address right,
                                std::size_t count, unsigned bytes) {
    auto size = byte_count(memory, count, bytes);
    if (!size) return Result<int>::failure(size.error);
    for (std::size_t i = 0; i < count; ++i) {
        auto a = load_unit(memory, left, i, bytes);
        if (!a) return Result<int>::failure(a.error);
        auto b = load_unit(memory, right, i, bytes);
        if (!b) return Result<int>::failure(b.error);
        if (a->bits != b->bits) return Result<int>::success(a->bits < b->bits ? -1 : 1);
    }
    return Result<int>::success(0);
}

Result<Address> wide_memory_find(Memory& memory, Address source, std::uint32_t value,
                                 std::size_t count, unsigned bytes) {
    auto size = byte_count(memory, count, bytes);
    if (!size) return Result<Address>::failure(size.error);
    if (bytes == 2) value &= 0xffffu;
    for (std::size_t i = 0; i < count; ++i) {
        auto unit = load_unit(memory, source, i, bytes);
        if (!unit) return Result<Address>::failure(unit.error);
        if (unit->bits == value)
            return memory.advance(source, static_cast<std::int64_t>(i * bytes));
    }
    return Result<Address>::success(Address{});
}

Result<Address> wide_memory_copy(Memory& memory, Address destination, Address source,
                                 std::size_t count, unsigned bytes) {
    return transfer(memory, destination, source, count, bytes);
}

Result<Address> wide_memory_move(Memory& memory, Address destination, Address source,
                                 std::size_t count, unsigned bytes) {
    return transfer(memory, destination, source, count, bytes);
}

Result<Address> wide_memory_set(Memory& memory, Address destination, std::uint32_t value,
                                std::size_t count, unsigned bytes) {
    auto size = byte_count(memory, count, bytes);
    if (!size) return Result<Address>::failure(size.error);
    if (!count) return Result<Address>::success(destination);
    std::vector<std::uint8_t> output;
    output.reserve(*size);
    for (std::size_t i = 0; i < count; ++i)
        for (unsigned j = 0; j < bytes; ++j)
            output.push_back(static_cast<std::uint8_t>(value >> (8 * j)));
    auto written = memory.write_bytes(destination, output);
    if (!written) return Result<Address>::failure(written.error);
    return Result<Address>::success(destination);
}

}
