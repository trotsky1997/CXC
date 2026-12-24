#pragma once
#include "stages.hpp"
#include <cstddef>
#include <cstdint>
#include <vector>

#if defined(__CUDACC__)
#define CXC_TYPE_QUERY_HD __host__ __device__
#else
#define CXC_TYPE_QUERY_HD
#endif

namespace cxc { namespace gpu_compile {

// This stage models lowered signed and unsigned integer types by width. It does
// not model C++ type identity, ranks, promotions, or implementation-defined types.
enum class IntegerSign : std::uint8_t { signed_integer, unsigned_integer };
struct IntegerType { IntegerSign sign = IntegerSign::signed_integer; std::uint8_t bits = 0; };

struct RepresentabilityQuery {
    IntegerType target;
    // Two's-complement mathematical value encoded as a sign and unsigned magnitude.
    bool negative = false;
    std::uint64_t magnitude = 0;
};
struct EqualityQuery { IntegerType left, right; };
struct UsualArithmeticQuery { IntegerType left, right; };

enum class TypeQueryState : std::uint8_t { ok, unsupported_width, invalid_sign };
struct RepresentabilityResult { TypeQueryState state = TypeQueryState::ok; bool representable = false; };
struct EqualityResult { TypeQueryState state = TypeQueryState::ok; bool equal = false; };
struct UsualArithmeticResult { TypeQueryState state = TypeQueryState::ok; IntegerType result{}; };

CXC_TYPE_QUERY_HD inline bool supported_integer_type(IntegerType t) noexcept {
    return (t.sign == IntegerSign::signed_integer || t.sign == IntegerSign::unsigned_integer) &&
           (t.bits == 8 || t.bits == 16 || t.bits == 32 || t.bits == 64);
}
CXC_TYPE_QUERY_HD inline std::uint64_t integer_mask(std::uint8_t bits) noexcept {
    return bits == 64 ? UINT64_MAX : ((std::uint64_t(1) << bits) - 1);
}
CXC_TYPE_QUERY_HD inline RepresentabilityResult query_representability(RepresentabilityQuery q) noexcept {
    RepresentabilityResult out{};
    if (q.target.sign != IntegerSign::signed_integer && q.target.sign != IntegerSign::unsigned_integer) {
        out.state = TypeQueryState::invalid_sign; return out;
    }
    if (!supported_integer_type(q.target)) { out.state = TypeQueryState::unsupported_width; return out; }
    const bool negative = q.negative && q.magnitude != 0;
    if (q.target.sign == IntegerSign::unsigned_integer) {
        out.representable = !negative && q.magnitude <= integer_mask(q.target.bits);
        return out;
    }
    const std::uint64_t positive_max = (std::uint64_t(1) << (q.target.bits - 1)) - 1;
    const std::uint64_t negative_max = std::uint64_t(1) << (q.target.bits - 1);
    out.representable = negative ? q.magnitude <= negative_max : q.magnitude <= positive_max;
    return out;
}
CXC_TYPE_QUERY_HD inline EqualityResult query_type_equality(EqualityQuery q) noexcept {
    EqualityResult out{};
    if ((q.left.sign != IntegerSign::signed_integer && q.left.sign != IntegerSign::unsigned_integer) ||
        (q.right.sign != IntegerSign::signed_integer && q.right.sign != IntegerSign::unsigned_integer)) {
        out.state = TypeQueryState::invalid_sign; return out;
    }
    if (!supported_integer_type(q.left) || !supported_integer_type(q.right)) {
        out.state = TypeQueryState::unsupported_width; return out;
    }
    out.equal = q.left.sign == q.right.sign && q.left.bits == q.right.bits;
    return out;
}
CXC_TYPE_QUERY_HD inline UsualArithmeticResult query_usual_arithmetic(UsualArithmeticQuery q) noexcept {
    UsualArithmeticResult out{};
    if ((q.left.sign != IntegerSign::signed_integer && q.left.sign != IntegerSign::unsigned_integer) ||
        (q.right.sign != IntegerSign::signed_integer && q.right.sign != IntegerSign::unsigned_integer)) {
        out.state = TypeQueryState::invalid_sign; return out;
    }
    if (!supported_integer_type(q.left) || !supported_integer_type(q.right)) {
        out.state = TypeQueryState::unsupported_width; return out;
    }
    if (q.left.sign == q.right.sign) {
        out.result = q.left.bits >= q.right.bits ? q.left : q.right;
        return out;
    }
    const IntegerType u = q.left.sign == IntegerSign::unsigned_integer ? q.left : q.right;
    const IntegerType s = q.left.sign == IntegerSign::signed_integer ? q.left : q.right;
    if (u.bits >= s.bits) out.result = u;
    else if (s.bits > u.bits) out.result = s;
    return out;
}

Outcome<std::vector<RepresentabilityResult>> representability_cpu(const std::vector<RepresentabilityQuery>&);
Outcome<std::vector<EqualityResult>> type_equality_cpu(const std::vector<EqualityQuery>&);
Outcome<std::vector<UsualArithmeticResult>> usual_arithmetic_cpu(const std::vector<UsualArithmeticQuery>&);
Outcome<std::vector<RepresentabilityResult>> representability_gpu(const std::vector<RepresentabilityQuery>&);
Outcome<std::vector<EqualityResult>> type_equality_gpu(const std::vector<EqualityQuery>&);
Outcome<std::vector<UsualArithmeticResult>> usual_arithmetic_gpu(const std::vector<UsualArithmeticQuery>&);
Outcome<std::vector<RepresentabilityResult>> representability(const std::vector<RepresentabilityQuery>&, Device);
Outcome<std::vector<EqualityResult>> type_equality(const std::vector<EqualityQuery>&, Device);
Outcome<std::vector<UsualArithmeticResult>> usual_arithmetic(const std::vector<UsualArithmeticQuery>&, Device);

} } // namespace cxc::gpu_compile
#undef CXC_TYPE_QUERY_HD
