#include "scalar.hpp"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>

namespace cxc { namespace interpret {
namespace {
using lowir::TypeKind;
using lowir::ConvertOp;

bool signed_integer_kind(TypeKind k) noexcept
{
    return integer_kind(k) && k != TypeKind::U8 && k != TypeKind::U16 && k != TypeKind::U32;
}

unsigned width(TypeKind k) noexcept
{
    switch (k) {
    case TypeKind::I1: return 1;
    case TypeKind::I8: case TypeKind::U8: return 8;
    case TypeKind::I16: case TypeKind::U16: return 16;
    case TypeKind::I32: case TypeKind::U32: return 32;
    case TypeKind::I64: return 64;
    default: return 0;
    }
}

bool signed_bits(TypeKind k, std::uint64_t bits, std::int64_t& out) noexcept
{
    const unsigned n = width(k);
    if (!n || !signed_integer_kind(k)) return false;
    if (n == 64) {
        std::memcpy(&out, &bits, sizeof(out));
        return true;
    }
    const std::uint64_t mask = (std::uint64_t(1) << n) - 1;
    bits &= mask;
    const std::uint64_t sign = std::uint64_t(1) << (n - 1);
    out = (bits & sign) ? static_cast<std::int64_t>(bits) - static_cast<std::int64_t>(std::uint64_t(1) << n)
                        : static_cast<std::int64_t>(bits);
    return true;
}

bool unsigned_bits(TypeKind k, std::uint64_t bits, std::uint64_t& out) noexcept
{
    const unsigned n = width(k);
    if (!n || !integer_kind(k) || signed_integer_kind(k)) return false;
    out = bits & (n == 64 ? ~std::uint64_t(0) : (std::uint64_t(1) << n) - 1);
    return true;
}

Result<Scalar> bad_type() { return Result<Scalar>::failure(ErrorCode::type, "invalid conversion source or target kind"); }
Result<Scalar> unsupported() { return Result<Scalar>::failure(ErrorCode::unsupported, "unsupported conversion kind or operation"); }
}

Result<Scalar> convert(ConvertOp op, Scalar source, TypeKind target)
{
    if (static_cast<unsigned>(op) >= lowir::kConvertOpCount)
        return Result<Scalar>::failure(ErrorCode::malformed, "invalid conversion operation");

    const unsigned sw = width(source.kind), tw = width(target);
    switch (op) {
    case ConvertOp::SExt: {
        if (!sw || !tw || !signed_integer_kind(source.kind) || !signed_integer_kind(target))
            return bad_type();
        if (tw <= sw) return bad_type();
        std::int64_t v;
        if (!signed_bits(source.kind, source.bits, v)) return bad_type();
        return make_integer(target, static_cast<std::uint64_t>(v));
    }
    case ConvertOp::ZExt: {
        if (!sw || !tw || !integer_kind(source.kind) || !integer_kind(target)) return bad_type();
        if (tw <= sw) return bad_type();
        const std::uint64_t bits = source.bits & (sw == 64 ? ~std::uint64_t(0) : (std::uint64_t(1) << sw) - 1);
        return make_integer(target, bits);
    }
    case ConvertOp::Trunc:
        if (!sw || !tw || !integer_kind(source.kind) || !integer_kind(target) || tw >= sw) return bad_type();
        return make_integer(target, source.bits);
    case ConvertOp::SIToFP: {
        if (!sw || !signed_integer_kind(source.kind)) return bad_type();
        if (!floating_kind(target) || (target != TypeKind::F32 && target != TypeKind::F64)) return unsupported();
        std::int64_t v;
        if (!signed_bits(source.kind, source.bits, v)) return bad_type();
        return make_float(target, static_cast<double>(v));
    }
    case ConvertOp::UIToFP: {
        if (!sw || !integer_kind(source.kind) || signed_integer_kind(source.kind)) return bad_type();
        if (!floating_kind(target) || (target != TypeKind::F32 && target != TypeKind::F64)) return unsupported();
        std::uint64_t v;
        if (!unsigned_bits(source.kind, source.bits, v)) return bad_type();
        return make_float(target, static_cast<double>(v));
    }
    case ConvertOp::FPToSI:
    case ConvertOp::FPToUI: {
        if (source.kind != TypeKind::F32 && source.kind != TypeKind::F64) return bad_type();
        if (!sw && target != TypeKind::I1) { /* integer target is checked below */ }
        if (!tw) return target == TypeKind::I128 ? unsupported() : bad_type();
        const bool to_signed = op == ConvertOp::FPToSI;
        if (to_signed != signed_integer_kind(target)) return bad_type();
        const double x = std::trunc(float_value(source));
        if (!std::isfinite(x)) return Result<Scalar>::failure(ErrorCode::overflow, "floating value is not finite");
        if (to_signed) {
            const double lower = -std::ldexp(1.0, static_cast<int>(tw - 1));
            const double upper = std::ldexp(1.0, static_cast<int>(tw - 1));
            if (x < lower || x >= upper) return Result<Scalar>::failure(ErrorCode::overflow, "floating value is outside signed integer range");
            return make_integer(target, static_cast<std::uint64_t>(static_cast<std::int64_t>(x)));
        }
        const double upper = std::ldexp(1.0, static_cast<int>(tw));
        if (x < 0.0 || x >= upper) return Result<Scalar>::failure(ErrorCode::overflow, "floating value is outside unsigned integer range");
        return make_integer(target, static_cast<std::uint64_t>(x));
    }
    case ConvertOp::FPExt:
    case ConvertOp::FPTrunc: {
        if ((source.kind != TypeKind::F32 && source.kind != TypeKind::F64) ||
            (target != TypeKind::F32 && target != TypeKind::F64)) return bad_type();
        if (op == ConvertOp::FPExt && !(source.kind == TypeKind::F32 && target == TypeKind::F64)) return bad_type();
        if (op == ConvertOp::FPTrunc && !(source.kind == TypeKind::F64 && target == TypeKind::F32)) return bad_type();
        // Preserve the exact f32 payload, including signed zero and NaN bits.
        if (source.kind == target) return Result<Scalar>::success(source);
        return make_float(target, float_value(source));
    }
    }
    return Result<Scalar>::failure(ErrorCode::malformed, "invalid conversion operation");
}

} } // namespace cxc::interpret
