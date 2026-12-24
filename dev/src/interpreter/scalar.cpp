#include "scalar.hpp"
#include <cstring>

namespace cxc { namespace interpret {
using K = lowir::TypeKind;

bool integer_kind(K k) noexcept {
    const auto width = lowir::integer_bits(k);
    return width != 0 && width <= 64;
}
bool floating_kind(K k) noexcept { return k == K::F32 || k == K::F64; }
std::uint64_t integer_mask(K k) noexcept {
    const auto width = lowir::integer_bits(k);
    return width == 64 ? ~std::uint64_t(0)
        : width > 0 && width < 64 ? (std::uint64_t(1) << width) - 1 : 0;
}
Result<Scalar> make_integer(K k, std::uint64_t bits) {
    if (!integer_kind(k)) return Result<Scalar>::failure(ErrorCode::type, "unsupported integer kind");
    return Result<Scalar>::success({k, bits & integer_mask(k)});
}
Result<Scalar> make_float(K k, double value) {
    if (k == K::F32) {
        const float f = static_cast<float>(value);
        std::uint32_t bits = 0;
        std::memcpy(&bits, &f, sizeof(bits));
        return Result<Scalar>::success({k, bits});
    }
    if (k == K::F64) {
        std::uint64_t bits = 0;
        std::memcpy(&bits, &value, sizeof(bits));
        return Result<Scalar>::success({k, bits});
    }
    return Result<Scalar>::failure(ErrorCode::type, "unsupported floating kind");
}
std::int64_t signed_value(Scalar value) noexcept {
    const auto width = lowir::integer_bits(value.kind);
    if (!width || width > 64) return 0;
    auto bits = value.bits & integer_mask(value.kind);
    if (width != 64 && width != 1 && !lowir::is_unsigned(value.kind) &&
        (bits & (std::uint64_t(1) << (width - 1))))
        bits |= ~integer_mask(value.kind);
    std::int64_t result;
    std::memcpy(&result, &bits, sizeof(result));
    return result;
}
double float_value(Scalar value) noexcept {
    if (value.kind == K::F32) {
        std::uint32_t bits = static_cast<std::uint32_t>(value.bits);
        float result;
        std::memcpy(&result, &bits, sizeof(result));
        return result;
    }
    if (value.kind == K::F64) {
        double result;
        std::memcpy(&result, &value.bits, sizeof(result));
        return result;
    }
    return static_cast<double>(signed_value(value));
}
bool truth(Scalar value) noexcept {
    if (floating_kind(value.kind)) return float_value(value) != 0;
    return integer_kind(value.kind) && (value.bits & integer_mask(value.kind)) != 0;
}
Result<Scalar> from_literal(K kind, lowir::Literal literal) {
    if (integer_kind(kind)) return make_integer(kind, literal.low);
    if (kind == K::F32) return Result<Scalar>::success({kind, literal.low & 0xffffffffu});
    if (kind == K::F64) return Result<Scalar>::success({kind, literal.low});
    return Result<Scalar>::failure(ErrorCode::type, "unsupported literal scalar kind");
}
Result<Scalar> binary(lowir::BinaryOp op, Scalar a, Scalar b) {
    if (a.kind != b.kind) return Result<Scalar>::failure(ErrorCode::type, "binary operand kinds differ");
    if (integer_kind(a.kind)) return integer_binary(op, a, b);
    if (floating_kind(a.kind)) return floating_binary(op, a, b);
    return Result<Scalar>::failure(ErrorCode::type, "unsupported binary operand kind");
}
Result<Scalar> unary(lowir::UnaryOp op, Scalar a) {
    if (integer_kind(a.kind)) return integer_unary(op, a);
    if (floating_kind(a.kind)) return floating_unary(op, a);
    return Result<Scalar>::failure(ErrorCode::type, "unsupported unary operand kind");
}
Result<Scalar> compare(lowir::ComparePredicate op, Scalar a, Scalar b) {
    if (a.kind != b.kind) return Result<Scalar>::failure(ErrorCode::type, "comparison operand kinds differ");
    if (integer_kind(a.kind)) return integer_compare(op, a, b);
    if (floating_kind(a.kind)) return floating_compare(op, a, b);
    return Result<Scalar>::failure(ErrorCode::type, "unsupported comparison operand kind");
}
} } // namespace cxc::interpret
