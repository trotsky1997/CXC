#include "wide_bounded_string_calls.hpp"

#include <limits>
#include <vector>

namespace cxc::interpret {
namespace {
using K = lowir::TypeKind;

bool supported(unsigned bytes) noexcept { return bytes == 2 || bytes == 4; }

Result<Scalar> unit(Memory& memory, Address source, std::size_t index,
                    unsigned bytes) {
    if (!supported(bytes))
        return Result<Scalar>::failure(ErrorCode::type,
                                       "wide character must be 16 or 32 bits");
    if (index > std::numeric_limits<std::size_t>::max() / bytes ||
        index > static_cast<std::size_t>(std::numeric_limits<std::int64_t>::max()) / bytes ||
        index >= memory.byte_limit() / bytes)
        return Result<Scalar>::failure(ErrorCode::limit, "wide character scan limit");

    const auto offset = index * bytes;
    auto at = memory.advance(source, static_cast<std::int64_t>(offset));
    if (!at) return Result<Scalar>::failure(at.error);
    return memory.load(*at, bytes == 2 ? K::U16 : K::U32);
}

Result<Address> position(Memory& memory, Address base, std::size_t index,
                         unsigned bytes) {
    if (index > std::numeric_limits<std::size_t>::max() / bytes ||
        index > static_cast<std::size_t>(std::numeric_limits<std::int64_t>::max()) / bytes)
        return Result<Address>::failure(ErrorCode::limit, "wide character offset limit");
    return memory.advance(base, static_cast<std::int64_t>(index * bytes));
}
} // namespace

Result<std::size_t> wide_bounded_length(Memory& memory, Address source,
                                        std::size_t count, unsigned bytes) {
    if (!supported(bytes))
        return Result<std::size_t>::failure(ErrorCode::type,
                                           "wide character must be 16 or 32 bits");
    for (std::size_t i = 0; i < count; ++i) {
        auto value = unit(memory, source, i, bytes);
        if (!value) return Result<std::size_t>::failure(value.error);
        if (!value->bits) return Result<std::size_t>::success(i);
    }
    return Result<std::size_t>::success(count);
}

Result<int> wide_bounded_compare(Memory& memory, Address left, Address right,
                                 std::size_t count, unsigned bytes) {
    if (!supported(bytes))
        return Result<int>::failure(ErrorCode::type,
                                    "wide character must be 16 or 32 bits");
    for (std::size_t i = 0; i < count; ++i) {
        auto a = unit(memory, left, i, bytes);
        if (!a) return Result<int>::failure(a.error);
        auto b = unit(memory, right, i, bytes);
        if (!b) return Result<int>::failure(b.error);
        if (a->bits != b->bits)
            return Result<int>::success(a->bits < b->bits ? -1 : 1);
        if (!a->bits) return Result<int>::success(0);
    }
    return Result<int>::success(0);
}

Result<Address> wide_bounded_copy(Memory& memory, Address destination,
                                  Address source, std::size_t count,
                                  unsigned bytes) {
    if (!supported(bytes))
        return Result<Address>::failure(ErrorCode::type,
                                       "wide character must be 16 or 32 bits");
    if (!count) return Result<Address>::success(destination);
    if (count > memory.byte_limit() / bytes)
        return Result<Address>::failure(ErrorCode::limit, "wide copy limit");

    std::vector<std::uint8_t> output;
    output.reserve(count * bytes);
    bool terminated = false;
    for (std::size_t i = 0; i < count; ++i) {
        auto value = unit(memory, source, i, bytes);
        if (!value) return Result<Address>::failure(value.error);
        for (unsigned j = 0; j < bytes; ++j)
            output.push_back(static_cast<std::uint8_t>(value->bits >> (8 * j)));
        if (!value->bits) {
            terminated = true;
            break;
        }
    }
    if (terminated) output.resize(count * bytes, 0);
    auto written = memory.write_bytes(destination, output);
    if (!written) return Result<Address>::failure(written.error);
    return Result<Address>::success(destination);
}

} // namespace cxc::interpret
