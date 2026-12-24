#include "math_exponent_calls.hpp"

#include <cmath>
#include <limits>

namespace cxc { namespace interpret {
namespace {
using lowir::TypeKind;

bool supported_float(Scalar value) noexcept
{
    return value.kind == TypeKind::F32 || value.kind == TypeKind::F64;
}

Result<Scalar> wrong_type()
{
    return Result<Scalar>::failure(ErrorCode::type, "invalid exponent math argument type");
}

Result<Scalar> scale(Scalar value, Scalar exponent)
{
    if (!supported_float(value) || exponent.kind != TypeKind::I32) return wrong_type();
    const auto n = signed_value(exponent);
    const double x = float_value(value);
    // Returning the original representation also preserves signed zero and NaN payloads.
    if (x == 0.0 || !std::isfinite(x)) return Result<Scalar>::success(value);
    static_assert(std::numeric_limits<int>::digits >= 31, "32-bit int required");
    if (value.kind == TypeKind::F32)
        return make_float(value.kind, std::scalbn(static_cast<float>(x), static_cast<int>(n)));
    return make_float(value.kind, std::scalbn(x, static_cast<int>(n)));
}

Result<Scalar> store_and_return(Memory& memory, Address destination,
                               Scalar stored, Scalar result)
{
    auto written = memory.store(destination, stored);
    if (!written) return Result<Scalar>::failure(written.error);
    if (!*written) return Result<Scalar>::failure(ErrorCode::invalid_address, "destination store failed");
    return Result<Scalar>::success(result);
}
}

Result<Scalar> math_ldexp(Scalar value, Scalar exponent)
{
    return scale(value, exponent);
}

Result<Scalar> math_scalbn(Scalar value, Scalar exponent)
{
    return scale(value, exponent);
}

Result<Scalar> math_ilogb(Scalar value)
{
    if (!supported_float(value)) return wrong_type();
    const double x = float_value(value);
    int exponent;
    if (x == 0.0) exponent = FP_ILOGB0;
    else if (std::isnan(x)) exponent = FP_ILOGBNAN;
    else if (std::isinf(x)) exponent = std::numeric_limits<int>::max();
    else exponent = std::ilogb(x);
    return make_integer(TypeKind::I32, static_cast<std::uint64_t>(exponent));
}

Result<Scalar> math_frexp(Scalar value, Memory& memory, Address exponent)
{
    if (!supported_float(value)) return wrong_type();
    const double x = float_value(value);
    int n = 0;
    Scalar fraction = value;
    if (std::isfinite(x) && x != 0.0) {
        const double f = std::frexp(x, &n);
        auto converted = make_float(value.kind, f);
        if (!converted) return converted;
        fraction = *converted;
    }
    // The exponent for infinity and NaN is unspecified by C. Use zero.
    auto stored = make_integer(TypeKind::I32, static_cast<std::uint64_t>(n));
    if (!stored) return stored;
    return store_and_return(memory, exponent, *stored, fraction);
}

Result<Scalar> math_modf(Scalar value, Memory& memory, Address integral)
{
    if (!supported_float(value)) return wrong_type();
    const double x = float_value(value);
    Scalar whole = value;
    Scalar fraction = value;
    if (std::isinf(x)) {
        auto zero = make_float(value.kind, std::copysign(0.0, x));
        if (!zero) return zero;
        fraction = *zero;
    } else if (!std::isnan(x)) {
        double ip = 0.0;
        const double fp = std::modf(x, &ip);
        auto i = make_float(value.kind, ip);
        if (!i) return i;
        auto f = make_float(value.kind, fp);
        if (!f) return f;
        whole = *i;
        fraction = *f;
    }
    return store_and_return(memory, integral, whole, fraction);
}

Result<Scalar> math_exponent_call(std::string_view name,
    std::span<const Scalar> arguments, Memory* memory, const Address* destination)
{
    enum class Operation { ldexp, scalbn, ilogb, frexp, modf };
    Operation op;
    TypeKind kind;
    if (name == "ldexp" || name == "ldexpf") op = Operation::ldexp;
    else if (name == "scalbn" || name == "scalbnf") op = Operation::scalbn;
    else if (name == "ilogb" || name == "ilogbf") op = Operation::ilogb;
    else if (name == "frexp" || name == "frexpf") op = Operation::frexp;
    else if (name == "modf" || name == "modff") op = Operation::modf;
    else return Result<Scalar>::failure(ErrorCode::unsupported, "unsupported exponent math function");
    kind = name.back() == 'f' && name != "frexp" && name != "modf" && name != "ilogb" && name != "ldexp" && name != "scalbn"
        ? TypeKind::F32 : TypeKind::F64;
    const bool scaling = op == Operation::ldexp || op == Operation::scalbn;
    const bool output = op == Operation::frexp || op == Operation::modf;
    if (arguments.size() != (scaling ? 2u : 1u))
        return Result<Scalar>::failure(ErrorCode::malformed, "incorrect exponent math argument count");
    if (arguments[0].kind != kind) return wrong_type();
    if (output && (!memory || !destination))
        return Result<Scalar>::failure(ErrorCode::invalid_address, "missing exponent math destination");
    if (!output && destination)
        return Result<Scalar>::failure(ErrorCode::malformed, "unexpected exponent math destination");
    switch (op) {
    case Operation::ldexp: return math_ldexp(arguments[0], arguments[1]);
    case Operation::scalbn: return math_scalbn(arguments[0], arguments[1]);
    case Operation::ilogb: return math_ilogb(arguments[0]);
    case Operation::frexp: return math_frexp(arguments[0], *memory, *destination);
    case Operation::modf: return math_modf(arguments[0], *memory, *destination);
    }
    return Result<Scalar>::failure(ErrorCode::malformed, "invalid exponent math operation");
}

} } // namespace cxc::interpret
