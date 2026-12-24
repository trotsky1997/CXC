#include "wide_token_calls.hpp"

#include <array>
#include <limits>

namespace cxc::interpret {
namespace {
using K = lowir::TypeKind;

bool supported(unsigned bytes) { return bytes == 2 || bytes == 4; }
bool null(Address value) { return value.allocation==lowir::kNoId&&value.generation==0&&value.offset==0; }

Result<Scalar> read_unit(Memory& memory, Address source, std::size_t index,
                         unsigned bytes) {
    if (!supported(bytes))
        return Result<Scalar>::failure(ErrorCode::type,
                                       "wide character must be 16 or 32 bits");
    if (index >= memory.byte_limit() / bytes ||
        index > static_cast<std::size_t>(std::numeric_limits<std::int64_t>::max()) / bytes)
        return Result<Scalar>::failure(ErrorCode::limit, "wide character scan limit");
    auto at = memory.advance(source, static_cast<std::int64_t>(index * bytes));
    if (!at) return Result<Scalar>::failure(at.error);
    return memory.load(*at, bytes == 2 ? K::U16 : K::U32);
}

Result<Address> unit_address(Memory& memory, Address source, std::size_t index,
                             unsigned bytes) {
    if (index > static_cast<std::size_t>(std::numeric_limits<std::int64_t>::max()) / bytes)
        return Result<Address>::failure(ErrorCode::limit, "wide character scan limit");
    return memory.advance(source, static_cast<std::int64_t>(index * bytes));
}

} // namespace

Result<Address> wide_wcstok(Memory& memory, Address string, Address delimiters,
                            Address state, unsigned bytes) {
    if (!supported(bytes))
        return Result<Address>::failure(ErrorCode::type,
                                       "wide character must be 16 or 32 bits");
    if (null(state))
        return Result<Address>::failure(ErrorCode::type, "wcstok state pointer is null");
    if (null(delimiters))
        return Result<Address>::failure(ErrorCode::type, "wcstok delimiter pointer is null");

    Address cursor = string;
    if (null(cursor)) {
        auto saved = memory.load_pointer(state);
        if (!saved) return Result<Address>::failure(saved.error);
        cursor = *saved;
    }
    if (null(cursor)) {
        auto cleared = memory.store_pointer(state, Address{});
        if (!cleared) return Result<Address>::failure(cleared.error);
        return Result<Address>::success(Address{});
    }

    // Delimiter membership is by code unit, matching wcstok's target wchar_t
    // representation and avoiding host locale or host wchar_t assumptions.
    std::array<bool, 256> ascii{};
    for (std::size_t i = 0;; ++i) {
        auto d = read_unit(memory, delimiters, i, bytes);
        if (!d) return Result<Address>::failure(d.error);
        if (!d->bits) break;
        if (d->bits < ascii.size()) ascii[static_cast<std::size_t>(d->bits)] = true;
    }

    auto is_delimiter = [&](std::uint64_t value) -> Result<bool> {
        if (value < ascii.size()) return Result<bool>::success(ascii[static_cast<std::size_t>(value)]);
        for (std::size_t i = 0;; ++i) {
            auto d = read_unit(memory, delimiters, i, bytes);
            if (!d) return Result<bool>::failure(d.error);
            if (!d->bits) return Result<bool>::success(false);
            if (d->bits == value) return Result<bool>::success(true);
        }
    };

    std::size_t index = 0;
    // Skip leading delimiters. The terminating NUL is never a delimiter.
    for (;;) {
        auto c = read_unit(memory, cursor, index, bytes);
        if (!c) return Result<Address>::failure(c.error);
        if (!c->bits) {
            auto end = unit_address(memory, cursor, index, bytes);
            if (!end) return Result<Address>::failure(end.error);
            auto saved = memory.store_pointer(state, *end);
            if (!saved) return Result<Address>::failure(saved.error);
            return Result<Address>::success(Address{});
        }
        auto match = is_delimiter(c->bits);
        if (!match) return Result<Address>::failure(match.error);
        if (!*match) break;
        ++index;
    }

    auto token = unit_address(memory, cursor, index, bytes);
    if (!token) return Result<Address>::failure(token.error);
    for (;;) {
        auto c = read_unit(memory, cursor, index, bytes);
        if (!c) return Result<Address>::failure(c.error);
        if (!c->bits) {
            auto end = unit_address(memory, cursor, index, bytes);
            if (!end) return Result<Address>::failure(end.error);
            auto saved = memory.store_pointer(state, *end);
            if (!saved) return Result<Address>::failure(saved.error);
            return Result<Address>::success(*token);
        }
        auto match = is_delimiter(c->bits);
        if (!match) return Result<Address>::failure(match.error);
        if (*match) {
            auto separator = unit_address(memory, cursor, index, bytes);
            if (!separator) return Result<Address>::failure(separator.error);
            auto nul = memory.store(*separator, Scalar{bytes == 2 ? K::U16 : K::U32, 0});
            if (!nul) return Result<Address>::failure(nul.error);
            auto next = unit_address(memory, cursor, index + 1, bytes);
            if (!next) return Result<Address>::failure(next.error);
            auto saved = memory.store_pointer(state, *next);
            if (!saved) return Result<Address>::failure(saved.error);
            return Result<Address>::success(*token);
        }
        ++index;
    }
}

} // namespace cxc::interpret
