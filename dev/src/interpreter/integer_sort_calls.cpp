#include "integer_sort_calls.hpp"

#include <algorithm>
#include <cstdint>
#include <limits>
#include <vector>

namespace cxc { namespace interpret {
namespace {

std::size_t width(lowir::TypeKind kind) noexcept {
    switch (kind) {
    case lowir::TypeKind::I32: case lowir::TypeKind::U32: return 4;
    case lowir::TypeKind::I64: return 8;
    default: return 0;
    }
}

bool is_signed(lowir::TypeKind kind) noexcept {
    return kind == lowir::TypeKind::I32 || kind == lowir::TypeKind::I64;
}

Result<std::uint64_t> read_bits(Memory& memory, Address base, std::size_t index,
                                lowir::TypeKind kind) {
    const auto w = width(kind);
    if (w == 0) return Result<std::uint64_t>::failure(ErrorCode::type, "unsupported integer array element type");
    if (index > std::numeric_limits<std::size_t>::max() / w)
        return Result<std::uint64_t>::failure(ErrorCode::overflow, "integer array offset overflow");
    auto at = memory.advance(base, static_cast<std::int64_t>(index * w));
    if (!at) return Result<std::uint64_t>::failure(at.error);
    auto value = memory.load(*at, kind);
    if (!value) return Result<std::uint64_t>::failure(value.error);
    return Result<std::uint64_t>::success(value->bits & integer_mask(kind));
}

Result<bool> write_bits(Memory& memory, Address base, std::size_t index,
                        lowir::TypeKind kind, std::uint64_t bits) {
    const auto w = width(kind);
    if (index > std::numeric_limits<std::size_t>::max() / w)
        return Result<bool>::failure(ErrorCode::overflow, "integer array offset overflow");
    auto at = memory.advance(base, static_cast<std::int64_t>(index * w));
    if (!at) return Result<bool>::failure(at.error);
    auto scalar = make_integer(kind, bits);
    if (!scalar) return Result<bool>::failure(scalar.error);
    return memory.store(*at, *scalar);
}

int compare_bits(std::uint64_t a, std::uint64_t b, lowir::TypeKind kind, bool unsigned_order) noexcept {
    if (!unsigned_order && is_signed(kind)) {
        if (kind == lowir::TypeKind::I32) {
            const auto x = static_cast<std::int32_t>(static_cast<std::uint32_t>(a));
            const auto y = static_cast<std::int32_t>(static_cast<std::uint32_t>(b));
            return x < y ? -1 : x > y ? 1 : 0;
        }
        const auto x = static_cast<std::int64_t>(a);
        const auto y = static_cast<std::int64_t>(b);
        return x < y ? -1 : x > y ? 1 : 0;
    }
    return a < b ? -1 : a > b ? 1 : 0;
}

Result<bool> check_size(std::size_t count, lowir::TypeKind kind) {
    const auto w = width(kind);
    if (!w) return Result<bool>::failure(ErrorCode::type, "unsupported integer array element type");
    if (count > std::numeric_limits<std::size_t>::max() / w)
        return Result<bool>::failure(ErrorCode::overflow, "integer array byte count overflow");
    return Result<bool>::success(true);
}
} // namespace

Result<bool> integer_sort(Memory& memory, Address base, std::size_t count,
                          lowir::TypeKind kind, bool unsigned_order) {
    auto checked = check_size(count, kind);
    if (!checked) return checked;
    if (!count) return Result<bool>::success(true);
    std::vector<std::uint64_t> values;
    values.reserve(count);
    for (std::size_t i = 0; i < count; ++i) {
        auto v = read_bits(memory, base, i, kind);
        if (!v) return Result<bool>::failure(v.error);
        values.push_back(*v);
    }
    std::sort(values.begin(), values.end(), [kind,unsigned_order](auto a, auto b) {
        return compare_bits(a, b, kind, unsigned_order) < 0;
    });
    for (std::size_t i = 0; i < count; ++i) {
        auto r = write_bits(memory, base, i, kind, values[i]);
        if (!r) return r;
    }
    return Result<bool>::success(true);
}

Result<std::int64_t> integer_binary_search(Memory& memory, Address base,
                                           std::size_t count, Scalar key, bool unsigned_order) {
    const auto kind = key.kind;
    auto checked = check_size(count, kind);
    if (!checked) return Result<std::int64_t>::failure(checked.error);
    if (!count) return Result<std::int64_t>::success(-1);
    std::size_t lo = 0, hi = count;
    while (lo < hi) {
        const std::size_t mid = lo + (hi - lo) / 2;
        auto v = read_bits(memory, base, mid, kind);
        if (!v) return Result<std::int64_t>::failure(v.error);
        if (compare_bits(*v, key.bits & integer_mask(kind), kind, unsigned_order) < 0) lo = mid + 1;
        else hi = mid;
    }
    if (lo == count) return Result<std::int64_t>::success(-1);
    auto v = read_bits(memory, base, lo, kind);
    if (!v) return Result<std::int64_t>::failure(v.error);
    return Result<std::int64_t>::success(compare_bits(*v, key.bits & integer_mask(kind), kind, unsigned_order) == 0
        ? static_cast<std::int64_t>(lo) : -1);
}

#define CX_SORT(name, kind) Result<bool> name(Memory& m, Address a, std::size_t n) { return integer_sort(m, a, n, lowir::TypeKind::kind); }
#define CX_SEARCH(name, typekind) Result<std::int64_t> name(Memory& m, Address a, std::size_t n, Scalar k) { if (k.kind != lowir::TypeKind::typekind) return Result<std::int64_t>::failure(ErrorCode::type, "binary-search key type mismatch"); return integer_binary_search(m, a, n, k); }
CX_SORT(cx_sort_i32, I32)
CX_SORT(cx_sort_u32, U32)
CX_SORT(cx_sort_i64, I64)
Result<bool> cx_sort_u64(Memory& m,Address a,std::size_t n) { return integer_sort(m,a,n,lowir::TypeKind::I64,true); }
CX_SEARCH(cx_bsearch_i32, I32)
CX_SEARCH(cx_bsearch_u32, U32)
CX_SEARCH(cx_bsearch_i64, I64)
Result<std::int64_t> cx_bsearch_u64(Memory& m,Address a,std::size_t n,Scalar key) {
    if(key.kind!=lowir::TypeKind::I64) return Result<std::int64_t>::failure(ErrorCode::type,"binary-search key type mismatch");
    return integer_binary_search(m,a,n,key,true);
}
#undef CX_SORT
#undef CX_SEARCH

} } // namespace cxc::interpret
