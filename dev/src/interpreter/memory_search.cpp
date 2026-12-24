#include "memory_search.hpp"
#include "memory_ops.hpp"

#include <limits>

namespace cxc { namespace interpret {
namespace {

Result<Address> indexed_address(Address base, std::size_t index) {
    if (index > std::numeric_limits<std::size_t>::max() - base.offset) {
        return Result<Address>::failure(ErrorCode::overflow, "symbolic address offset overflow");
    }
    base.offset += index;
    return Result<Address>::success(base);
}

Result<std::uint8_t> read_byte(Memory& memory, Address base, std::size_t index) {
    auto address = indexed_address(base, index);
    if (!address) return Result<std::uint8_t>::failure(address.error);
    auto byte = memory.load(*address, lowir::TypeKind::U8);
    if (!byte) return Result<std::uint8_t>::failure(byte.error);
    return Result<std::uint8_t>::success(static_cast<std::uint8_t>(byte->bits));
}

} // namespace

Result<Address> memory_memchr(Memory& memory, Address source, std::uint8_t value,
                             std::size_t count) {
    for (std::size_t i = 0; i < count; ++i) {
        auto byte = read_byte(memory, source, i);
        if (!byte) return Result<Address>::failure(byte.error);
        if (*byte == value) return indexed_address(source, i);
    }
    return Result<Address>::success(Address{});
}

Result<Address> memory_memrchr(Memory& memory, Address source, std::uint8_t value,
                              std::size_t count) {
    for (std::size_t i = count; i != 0; --i) {
        auto byte = read_byte(memory, source, i - 1);
        if (!byte) return Result<Address>::failure(byte.error);
        if (*byte == value) return indexed_address(source, i - 1);
    }
    return Result<Address>::success(Address{});
}

Result<Address> memory_memmem(Memory& memory, Address haystack,
                             std::size_t haystack_count, Address needle,
                             std::size_t needle_count) {
    if (needle_count == 0) return Result<Address>::success(haystack);
    if (needle_count > haystack_count) return Result<Address>::success(Address{});

    const std::size_t last = haystack_count - needle_count;
    for (std::size_t start = 0;; ++start) {
        bool match = true;
        for (std::size_t j = 0; j < needle_count; ++j) {
            auto expected = read_byte(memory, needle, j);
            if (!expected) return Result<Address>::failure(expected.error);
            auto actual = read_byte(memory, haystack, start + j);
            if (!actual) return Result<Address>::failure(actual.error);
            if (*actual != *expected) {
                match = false;
                break;
            }
        }
        if (match) return indexed_address(haystack, start);
        if (start == last) break;
    }
    return Result<Address>::success(Address{});
}

Result<Address> memory_memccpy(Memory& memory, Address destination,
                              Address source, std::uint8_t value,
                              std::size_t count) {
    if (count == 0) return Result<Address>::success(Address{});

    auto found = memory_memchr(memory, source, value, count);
    if (!found) return Result<Address>::failure(found.error);
    const bool matched = found->allocation != lowir::kNoId;
    const std::size_t bytes = matched ? found->offset - source.offset + 1 : count;

    // Compute the return address before modifying memory.
    Result<Address> end = matched ? indexed_address(destination, bytes)
                                  : Result<Address>::success(Address{});
    if (!end) return end;
    auto copied = memory_move(memory, destination, source, bytes);
    if (!copied) return Result<Address>::failure(copied.error);
    return end;
}

} } // namespace cxc::interpret
