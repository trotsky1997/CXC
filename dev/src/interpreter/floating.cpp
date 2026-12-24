#include "scalar.hpp"

#include <cmath>
#include <cstring>

namespace cxc { namespace interpret {
namespace {

template<class T> T load_float(std::uint64_t bits) noexcept
{
    T value;
    std::memcpy(&value, &bits, sizeof(value));
    return value;
}

template<class T> std::uint64_t store_float(T value) noexcept
{
    std::uint64_t bits = 0;
    std::memcpy(&bits, &value, sizeof(value));
    return bits;
}

bool valid_float_pair(Scalar a, Scalar b) noexcept
{
    return floating_kind(a.kind) && a.kind == b.kind &&
           (a.kind == lowir::TypeKind::F32 || a.kind == lowir::TypeKind::F64);
}

Result<Scalar> unsupported(const char* message)
{
    return Result<Scalar>::failure(ErrorCode::unsupported, message);
}

} // namespace

Result<Scalar> floating_binary(lowir::BinaryOp op, Scalar a, Scalar b)
{
    if (!valid_float_pair(a, b))
        return Result<Scalar>::failure(ErrorCode::type, "floating binary operands must have the same F32 or F64 type");

    if (a.kind == lowir::TypeKind::F32)
    {
        const float x = load_float<float>(a.bits);
        const float y = load_float<float>(b.bits);
        // The volatile store makes the result round at the F32 operation boundary,
        // even on targets that otherwise retain intermediates at wider precision.
        volatile float rounded = 0.0f;
        switch (op)
        {
        case lowir::BinaryOp::Add: rounded = x + y; break;
        case lowir::BinaryOp::Sub: rounded = x - y; break;
        case lowir::BinaryOp::Mul: rounded = x * y; break;
        case lowir::BinaryOp::Div: rounded = x / y; break;
        default: return unsupported("binary operation is not defined for floating values");
        }
        return Result<Scalar>::success({a.kind, store_float<float>(rounded)});
    }

    const double x = load_float<double>(a.bits);
    const double y = load_float<double>(b.bits);
    volatile double rounded = 0.0;
    switch (op)
    {
    case lowir::BinaryOp::Add: rounded = x + y; break;
    case lowir::BinaryOp::Sub: rounded = x - y; break;
    case lowir::BinaryOp::Mul: rounded = x * y; break;
    case lowir::BinaryOp::Div: rounded = x / y; break;
    default: return unsupported("binary operation is not defined for floating values");
    }
    return Result<Scalar>::success({a.kind, store_float<double>(rounded)});
}

Result<Scalar> floating_unary(lowir::UnaryOp op, Scalar value)
{
    if (value.kind != lowir::TypeKind::F32 && value.kind != lowir::TypeKind::F64)
        return Result<Scalar>::failure(ErrorCode::type, "floating unary operand must be F32 or F64");

    if (value.kind == lowir::TypeKind::F32)
    {
        const float x = load_float<float>(value.bits);
        switch (op)
        {
        case lowir::UnaryOp::Neg:
            return Result<Scalar>::success({value.kind, value.bits ^ UINT64_C(0x80000000)});
        case lowir::UnaryOp::Sqrt: {
            volatile float rounded = std::sqrt(x);
            return Result<Scalar>::success({value.kind, store_float<float>(rounded)});
        }
        default: return unsupported("unary operation is not defined for floating values");
        }
    }

    const double x = load_float<double>(value.bits);
    switch (op)
    {
    case lowir::UnaryOp::Neg:
        return Result<Scalar>::success({value.kind, value.bits ^ UINT64_C(0x8000000000000000)});
    case lowir::UnaryOp::Sqrt: {
        volatile double rounded = std::sqrt(x);
        return Result<Scalar>::success({value.kind, store_float<double>(rounded)});
    }
    default: return unsupported("unary operation is not defined for floating values");
    }
}

Result<Scalar> floating_compare(lowir::ComparePredicate predicate, Scalar a, Scalar b)
{
    if (!valid_float_pair(a, b))
        return Result<Scalar>::failure(ErrorCode::type, "floating comparison operands must have the same F32 or F64 type");

    bool result = false;
    if (a.kind == lowir::TypeKind::F32)
    {
        const float x = load_float<float>(a.bits);
        const float y = load_float<float>(b.bits);
        switch (predicate)
        {
        case lowir::ComparePredicate::Eq: result = x == y; break;
        case lowir::ComparePredicate::Ne: result = x != y; break;
        case lowir::ComparePredicate::Lt:
        case lowir::ComparePredicate::Ult: result = x < y; break;
        case lowir::ComparePredicate::Le:
        case lowir::ComparePredicate::Ule: result = x <= y; break;
        case lowir::ComparePredicate::Gt:
        case lowir::ComparePredicate::Ugt: result = x > y; break;
        case lowir::ComparePredicate::Ge:
        case lowir::ComparePredicate::Uge: result = x >= y; break;
        default: return unsupported("unknown floating comparison predicate");
        }
    }
    else
    {
        const double x = load_float<double>(a.bits);
        const double y = load_float<double>(b.bits);
        switch (predicate)
        {
        case lowir::ComparePredicate::Eq: result = x == y; break;
        case lowir::ComparePredicate::Ne: result = x != y; break;
        case lowir::ComparePredicate::Lt:
        case lowir::ComparePredicate::Ult: result = x < y; break;
        case lowir::ComparePredicate::Le:
        case lowir::ComparePredicate::Ule: result = x <= y; break;
        case lowir::ComparePredicate::Gt:
        case lowir::ComparePredicate::Ugt: result = x > y; break;
        case lowir::ComparePredicate::Ge:
        case lowir::ComparePredicate::Uge: result = x >= y; break;
        default: return unsupported("unknown floating comparison predicate");
        }
    }
    return make_integer(lowir::TypeKind::I1, result ? 1 : 0);
}

} } // namespace cxc::interpret
