#include "float_classify_calls.hpp"

#include <cmath>
#include <cstdint>

namespace cxc { namespace interpret {
namespace {

struct Classification {
    bool negative;
    int category;
};

// Decode the stored IEEE binary32/binary64 representation directly. This
// preserves the sign of zero and NaNs and never evaluates a signaling NaN.
Result<Classification> classify_bits(Scalar value)
{
    unsigned fraction_bits;
    std::uint64_t exponent_mask;
    unsigned sign_shift;
    switch (value.kind)
    {
    case lowir::TypeKind::F32:
        fraction_bits = 23;
        exponent_mask = UINT64_C(0xff);
        sign_shift = 31;
        break;
    case lowir::TypeKind::F64:
        fraction_bits = 52;
        exponent_mask = UINT64_C(0x7ff);
        sign_shift = 63;
        break;
    default:
        return Result<Classification>::failure(ErrorCode::type,
            "floating classification operand must be F32 or F64");
    }

    const auto fraction_mask = (UINT64_C(1) << fraction_bits) - 1;
    const auto fraction = value.bits & fraction_mask;
    const auto exponent = (value.bits >> fraction_bits) & exponent_mask;
    const bool negative = ((value.bits >> sign_shift) & 1) != 0;
    int category;
    if (exponent == exponent_mask)
        category = fraction == 0 ? FP_INFINITE : FP_NAN;
    else if (exponent == 0)
        category = fraction == 0 ? FP_ZERO : FP_SUBNORMAL;
    else
        category = FP_NORMAL;
    return Result<Classification>::success({negative, category});
}

enum class Query { signbit, finite, nan, inf, normal, classify };

Result<Scalar> evaluate(Query query, Scalar value, lowir::TypeKind result_kind)
{
    const auto classification = classify_bits(value);
    if (!classification)
        return Result<Scalar>::failure(classification.error);
    if (!integer_kind(result_kind))
        return Result<Scalar>::failure(ErrorCode::type,
            "floating classification result must have integer type");

    const int category = classification->category;
    std::uint64_t result = 0;
    switch (query)
    {
    case Query::signbit: result = classification->negative ? 1 : 0; break;
    case Query::finite: result = category != FP_INFINITE && category != FP_NAN ? 1 : 0; break;
    case Query::nan: result = category == FP_NAN ? 1 : 0; break;
    case Query::inf: result = category == FP_INFINITE ? 1 : 0; break;
    case Query::normal: result = category == FP_NORMAL ? 1 : 0; break;
    case Query::classify: result = static_cast<std::uint64_t>(category); break;
    }
    return make_integer(result_kind, result);
}

} // namespace

Result<Scalar> float_signbit(Scalar value, lowir::TypeKind result_kind)
{
    return evaluate(Query::signbit, value, result_kind);
}

Result<Scalar> float_isfinite(Scalar value, lowir::TypeKind result_kind)
{
    return evaluate(Query::finite, value, result_kind);
}

Result<Scalar> float_isnan(Scalar value, lowir::TypeKind result_kind)
{
    return evaluate(Query::nan, value, result_kind);
}

Result<Scalar> float_isinf(Scalar value, lowir::TypeKind result_kind)
{
    return evaluate(Query::inf, value, result_kind);
}

Result<Scalar> float_isnormal(Scalar value, lowir::TypeKind result_kind)
{
    return evaluate(Query::normal, value, result_kind);
}

Result<Scalar> float_fpclassify(Scalar value, lowir::TypeKind result_kind)
{
    return evaluate(Query::classify, value, result_kind);
}

} } // namespace cxc::interpret
