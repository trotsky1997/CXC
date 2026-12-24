#include "wide_string_search_calls.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

namespace cxc::interpret {
namespace {

bool supported(unsigned bytes) {
    return bytes == 2 || bytes == 4;
}

Result<std::vector<std::uint32_t>> read_wide_string(
    Memory& memory, Address source, unsigned bytes) {
    using Units = std::vector<std::uint32_t>;
    if (!supported(bytes))
        return Result<Units>::failure(ErrorCode::type,
                                      "wide character must be 16 or 32 bits");

    Units units;
    for (std::size_t i = 0;; ++i) {
        if (i >= memory.byte_limit() / bytes ||
            i > static_cast<std::uint64_t>(
                    std::numeric_limits<std::int64_t>::max()) / bytes)
            return Result<Units>::failure(ErrorCode::limit,
                                          "wide character scan limit");

        auto at = memory.advance(source, static_cast<std::int64_t>(i) * bytes);
        if (!at) return Result<Units>::failure(at.error);
        auto value = memory.load(*at, bytes == 2 ? lowir::TypeKind::U16
                                                  : lowir::TypeKind::U32);
        if (!value) return Result<Units>::failure(value.error);
        if (!value->bits) return Result<Units>::success(std::move(units));
        units.push_back(static_cast<std::uint32_t>(value->bits));
    }
}

// The index comes from a successfully terminated scan, including its NUL.
Result<Address> unit_address(Memory& memory, Address source,
                             std::size_t index, unsigned bytes) {
    return memory.advance(source, static_cast<std::int64_t>(index) * bytes);
}

} // namespace

Result<Address> wide_wcsrchr(Memory& memory, Address source,
                             std::uint32_t wanted, unsigned bytes) {
    if (!supported(bytes) || (bytes == 2 && wanted > 0xffff))
        return Result<Address>::failure(ErrorCode::type,
                                         "wide character outside type");

    auto units = read_wide_string(memory, source, bytes);
    if (!units) return Result<Address>::failure(units.error);
    if (wanted == 0) return unit_address(memory, source, units->size(), bytes);
    for (std::size_t i = units->size(); i != 0; --i) {
        if ((*units)[i - 1] == wanted)
            return unit_address(memory, source, i - 1, bytes);
    }
    return Result<Address>::success(Address{});
}

Result<Address> wide_wcsstr(Memory& memory, Address source, Address needle,
                            unsigned bytes) {
    auto haystack = read_wide_string(memory, source, bytes);
    if (!haystack) return Result<Address>::failure(haystack.error);
    auto pattern = read_wide_string(memory, needle, bytes);
    if (!pattern) return Result<Address>::failure(pattern.error);
    if (pattern->empty()) return unit_address(memory, source, 0, bytes);

    auto found = std::search(haystack->begin(), haystack->end(),
                             pattern->begin(), pattern->end());
    if (found == haystack->end()) return Result<Address>::success(Address{});
    return unit_address(memory, source,
                        static_cast<std::size_t>(found - haystack->begin()), bytes);
}

} // namespace cxc::interpret
