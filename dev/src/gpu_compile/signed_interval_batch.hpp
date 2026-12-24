#pragma once
#include "lowir_signed_range.hpp"
#include "stages.hpp"
#include <cstdint>
#include <vector>

#if defined(__CUDACC__)
#define CXC_SI_HD __host__ __device__
#else
#define CXC_SI_HD
#endif

namespace cxc { namespace gpu_compile {

enum class SignedIntervalOp : std::uint8_t { add, sub, select, compare, mul };
enum class SignedPredicate : std::uint8_t { eq, ne, lt, le, gt, ge };

// All value operands have width. For select, lhs and rhs are the true
// and false arms and condition is an independent signed interval.
// A zero condition is false; every nonzero condition is true.
// Compare returns a Boolean interval with width 8.
struct SignedIntervalInput {
    SignedIntervalOp op = SignedIntervalOp::add;
    unsigned width = 64;
    SignedRange lhs{}, rhs{}, condition{};
    SignedPredicate predicate = SignedPredicate::eq;
};

CXC_SI_HD inline std::int64_t signed_interval_min(unsigned width) noexcept {
    return width == 64 ? (-INT64_C(9223372036854775807) - 1)
                       : -(INT64_C(1) << (width - 1));
}
CXC_SI_HD inline std::int64_t signed_interval_max(unsigned width) noexcept {
    return width == 64 ? INT64_C(9223372036854775807)
                       : (INT64_C(1) << (width - 1)) - 1;
}
CXC_SI_HD inline bool signed_interval_width(unsigned width) noexcept {
    return width == 8 || width == 16 || width == 32 || width == 64;
}
CXC_SI_HD inline bool signed_interval_valid(SignedRange r, unsigned width) noexcept {
    return signed_interval_width(width) && r.known && r.width == width &&
           r.minimum <= r.maximum && r.minimum >= signed_interval_min(width) &&
           r.maximum <= signed_interval_max(width);
}
CXC_SI_HD inline SignedRange signed_interval_unknown(unsigned width) noexcept {
    return {false, width, 0, 0};
}
CXC_SI_HD inline SignedRange signed_interval_known(unsigned width, std::int64_t lo,
                                                   std::int64_t hi) noexcept {
    return {true, width, lo, hi};
}

// Check bounds before evaluating signed arithmetic, including at width 64.
CXC_SI_HD inline bool signed_interval_add(std::int64_t a, std::int64_t b,
                                          unsigned w, std::int64_t& result) noexcept {
    const auto lo = signed_interval_min(w), hi = signed_interval_max(w);
    if ((b > 0 && a > hi - b) || (b < 0 && a < lo - b)) return false;
    result = a + b;
    return true;
}
CXC_SI_HD inline bool signed_interval_sub(std::int64_t a, std::int64_t b,
                                          unsigned w, std::int64_t& result) noexcept {
    const auto lo = signed_interval_min(w), hi = signed_interval_max(w);
    if ((b > 0 && a < lo + b) || (b < 0 && a > hi + b)) return false;
    result = a - b;
    return true;
}
// Operands must be valid values of width w. Division checks avoid negating
// the minimum signed value and avoid evaluating an overflowing product.
CXC_SI_HD inline bool signed_interval_mul(std::int64_t a, std::int64_t b,
                                          unsigned w, std::int64_t& result) noexcept {
    const auto lo = signed_interval_min(w), hi = signed_interval_max(w);
    if (a > 0) {
        if ((b > 0 && a > hi / b) || (b < 0 && b < lo / a)) return false;
    } else if (a < 0) {
        if ((b > 0 && a < lo / b) || (b < 0 && a < hi / b)) return false;
    }
    result = a * b;
    return true;
}

// Unknown includes malformed operands, unsupported operations and possible
// signed overflow. No wrapping or saturation is assumed.
CXC_SI_HD inline SignedRange signed_interval_transfer(const SignedIntervalInput& in) noexcept {
    const unsigned w = in.width;
    const unsigned result_width = in.op == SignedIntervalOp::compare ? 8 : w;
    const SignedRange unknown = signed_interval_unknown(result_width);
    if (!signed_interval_width(w)) return unknown;
    const SignedRange a = in.lhs, b = in.rhs;
    const bool av = signed_interval_valid(a, w), bv = signed_interval_valid(b, w);
    if (in.op == SignedIntervalOp::select) {
        const SignedRange c = in.condition;
        // Conditions may have any supported signed width.
        const bool cv = signed_interval_valid(c, c.width);
        if (cv && c.minimum == 0 && c.maximum == 0) return bv ? b : unknown;
        if (cv && (c.maximum < 0 || c.minimum > 0)) return av ? a : unknown;
        if (!av || !bv) return unknown;
        return signed_interval_known(w, a.minimum < b.minimum ? a.minimum : b.minimum,
                                        a.maximum > b.maximum ? a.maximum : b.maximum);
    }
    if (!av || !bv) return unknown;
    std::int64_t lo = 0, hi = 0;
    if (in.op == SignedIntervalOp::add) {
        if (!signed_interval_add(a.minimum, b.minimum, w, lo) ||
            !signed_interval_add(a.maximum, b.maximum, w, hi)) return unknown;
        return signed_interval_known(w, lo, hi);
    }
    if (in.op == SignedIntervalOp::sub) {
        if (!signed_interval_sub(a.minimum, b.maximum, w, lo) ||
            !signed_interval_sub(a.maximum, b.minimum, w, hi)) return unknown;
        return signed_interval_known(w, lo, hi);
    }
    if (in.op == SignedIntervalOp::mul) {
        std::int64_t ll = 0, lh = 0, hl = 0, hh = 0;
        if (!signed_interval_mul(a.minimum, b.minimum, w, ll) ||
            !signed_interval_mul(a.minimum, b.maximum, w, lh) ||
            !signed_interval_mul(a.maximum, b.minimum, w, hl) ||
            !signed_interval_mul(a.maximum, b.maximum, w, hh)) return unknown;
        lo = hi = ll;
        if (lh < lo) lo = lh;
        if (hl < lo) lo = hl;
        if (hh < lo) lo = hh;
        if (lh > hi) hi = lh;
        if (hl > hi) hi = hl;
        if (hh > hi) hi = hh;
        return signed_interval_known(w, lo, hi);
    }
    if (in.op != SignedIntervalOp::compare) return unknown;
    bool yes = false, no = false;
    switch (in.predicate) {
    case SignedPredicate::eq:
        yes = a.minimum == a.maximum && b.minimum == b.maximum && a.minimum == b.minimum;
        no = a.maximum < b.minimum || b.maximum < a.minimum;
        break;
    case SignedPredicate::ne:
        no = a.minimum == a.maximum && b.minimum == b.maximum && a.minimum == b.minimum;
        yes = a.maximum < b.minimum || b.maximum < a.minimum;
        break;
    case SignedPredicate::lt: yes = a.maximum < b.minimum; no = a.minimum >= b.maximum; break;
    case SignedPredicate::le: yes = a.maximum <= b.minimum; no = a.minimum > b.maximum; break;
    case SignedPredicate::gt: yes = a.minimum > b.maximum; no = a.maximum <= b.minimum; break;
    case SignedPredicate::ge: yes = a.minimum >= b.maximum; no = a.maximum < b.minimum; break;
    default: return unknown;
    }
    return signed_interval_known(8, yes ? 1 : 0, no ? 0 : 1);
}

Outcome<std::vector<SignedRange>> signed_interval_batch_cpu(const std::vector<SignedIntervalInput>& inputs);
Outcome<std::vector<SignedRange>> signed_interval_batch_gpu(const std::vector<SignedIntervalInput>& inputs);
Outcome<std::vector<SignedRange>> signed_interval_batch(const std::vector<SignedIntervalInput>& inputs, Device requested);

} } // namespace cxc::gpu_compile
#undef CXC_SI_HD
