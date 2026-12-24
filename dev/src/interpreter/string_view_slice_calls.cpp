#include "string_view_slice_calls.hpp"

#include <algorithm>
#include <cstdint>
#include <limits>

namespace cxc { namespace interpret {
namespace {

Result<Address> byte_address(Memory& memory, Address base, std::size_t offset) {
    if (offset > static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max()))
        return Result<Address>::failure(ErrorCode::bounds, "string view offset exceeds address displacement limit");
    if (offset == 0) return Result<Address>::success(base);
    return memory.advance(base, static_cast<std::int64_t>(offset));
}

Result<bool> check_range(Memory& memory, StringViewSlice view, std::size_t count) {
    if (count > view.size || count > memory.byte_limit())
        return Result<bool>::failure(ErrorCode::bounds, "string view range exceeds byte limit");
    if (count == 0) return Result<bool>::success(true);
    return memory.range(view.address, count);
}

Result<std::uint8_t> read_byte(Memory& memory, StringViewSlice view, std::size_t offset) {
    if (offset >= view.size)
        return Result<std::uint8_t>::failure(ErrorCode::bounds, "string view offset out of range");
    auto at = byte_address(memory, view.address, offset);
    if (!at) return Result<std::uint8_t>::failure(at.error);
    auto value = memory.load(*at, lowir::TypeKind::U8);
    if (!value) return Result<std::uint8_t>::failure(value.error);
    return Result<std::uint8_t>::success(static_cast<std::uint8_t>(value->bits));
}

} // namespace

Result<StringViewSlice> string_view_slice(Memory& memory, StringViewSlice source,
                                         std::size_t offset, std::size_t count) {
    if (offset > source.size || count > source.size - offset)
        return Result<StringViewSlice>::failure(ErrorCode::bounds, "invalid string view slice");
    if (offset > memory.byte_limit() || count > memory.byte_limit() - offset)
        return Result<StringViewSlice>::failure(ErrorCode::bounds, "string view slice exceeds byte limit");
    // Empty slices need no memory access, including when the base is null.
    if (offset == 0 && count == 0)
        return Result<StringViewSlice>::success({source.address, 0});
    auto start = byte_address(memory, source.address, offset);
    if (!start) return Result<StringViewSlice>::failure(start.error);
    auto valid = check_range(memory, {*start, count}, count);
    if (!valid) return Result<StringViewSlice>::failure(valid.error);
    return Result<StringViewSlice>::success({*start, count});
}

Result<int> string_view_compare(Memory& memory, StringViewSlice left,
                                StringViewSlice right, std::size_t count) {
    const auto common = std::min(count, std::min(left.size, right.size));
    auto left_range = check_range(memory, left, std::min(count, left.size));
    if (!left_range) return Result<int>::failure(left_range.error);
    auto right_range = check_range(memory, right, std::min(count, right.size));
    if (!right_range) return Result<int>::failure(right_range.error);
    for (std::size_t i = 0; i < common; ++i) {
        auto a = read_byte(memory, left, i);
        if (!a) return Result<int>::failure(a.error);
        auto b = read_byte(memory, right, i);
        if (!b) return Result<int>::failure(b.error);
        if (*a < *b) return Result<int>::success(-1);
        if (*a > *b) return Result<int>::success(1);
    }
    const auto a_size = std::min(left.size, count);
    const auto b_size = std::min(right.size, count);
    return Result<int>::success(a_size < b_size ? -1 : a_size > b_size ? 1 : 0);
}

Result<std::optional<std::size_t>> string_view_find(Memory& memory,
                                                    StringViewSlice source,
                                                    StringViewSlice needle) {
    using Match = std::optional<std::size_t>;
    if (needle.size == 0) return Result<Match>::success(Match{0});
    if (needle.size > source.size) return Result<Match>::success(std::nullopt);
    auto source_range = check_range(memory, source, source.size);
    if (!source_range) return Result<Match>::failure(source_range.error);
    auto needle_range = check_range(memory, needle, needle.size);
    if (!needle_range) return Result<Match>::failure(needle_range.error);
    const auto last = source.size - needle.size;
    for (std::size_t i = 0; i <= last; ++i) {
        bool match = true;
        for (std::size_t j = 0; j < needle.size; ++j) {
            auto a = read_byte(memory, source, i + j);
            if (!a) return Result<Match>::failure(a.error);
            auto b = read_byte(memory, needle, j);
            if (!b) return Result<Match>::failure(b.error);
            if (*a != *b) { match = false; break; }
        }
        if (match) return Result<Match>::success(Match{i});
    }
    return Result<Match>::success(std::nullopt);
}

} } // namespace cxc::interpret
