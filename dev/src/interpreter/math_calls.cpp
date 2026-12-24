#include "math_calls.hpp"

#include <cmath>
#include <limits>
#include <string>

namespace cxc { namespace interpret {
namespace {
using K = lowir::TypeKind;
using Ret = Result<RuntimeValue>;

Ret fail(ErrorCode code, const char* message) {
    return Ret::failure(code, message);
}

Ret float_result(K kind, double value) {
    auto scalar = make_float(kind, value);
    if (!scalar) return Ret::failure(scalar.error);
    return Ret::success(RuntimeValue{*scalar});
}

Ret signed_abs(K kind, Scalar input) {
    const unsigned width = kind == K::I8 ? 8 : kind == K::I16 ? 16 :
        kind == K::I32 ? 32 : 64;
    const std::int64_t value = signed_value(input);
    const std::int64_t minimum = width == 64
        ? (std::numeric_limits<std::int64_t>::min)()
        : -(std::int64_t(1) << (width - 1));
    if (value == minimum) return fail(ErrorCode::overflow, "integer absolute value overflow");
    auto scalar = make_integer(kind, value < 0 ? std::uint64_t(-value) : std::uint64_t(value));
    if (!scalar) return Ret::failure(scalar.error);
    return Ret::success(RuntimeValue{*scalar});
}
}

Ret math_call(lowir::MathFunction function, std::string_view name,
    const lowir::Signature& signature, const std::vector<lowir::Parameter>& parameters,
    const std::vector<RuntimeValue>& args) {
    if (signature.parameter_count != args.size() || parameters.size() <
        std::size_t(signature.first_parameter) + signature.parameter_count)
        return fail(ErrorCode::malformed, "math call arguments do not match signature");
    const bool power = function == lowir::MathFunction::Pow;
    const bool absolute = function == lowir::MathFunction::Abs;
    const bool unary = function == lowir::MathFunction::Fabs || absolute ||
        function == lowir::MathFunction::Sqrt || function == lowir::MathFunction::Sin ||
        function == lowir::MathFunction::Cos;
    if ((!unary && !power) || args.size() != (power ? 2u : 1u))
        return fail(ErrorCode::external_call, "unsupported math call shape");

    const bool single = name == "fabsf" || name == "sqrtf" || name == "sinf" ||
        name == "cosf" || name == "powf";
    const bool name_matches =
        (function == lowir::MathFunction::Fabs && (name == "fabs" || name == "fabsf")) ||
        (function == lowir::MathFunction::Abs && (name == "abs" || name == "labs" || name == "llabs")) ||
        (function == lowir::MathFunction::Pow && (name == "pow" || name == "powf")) ||
        (function == lowir::MathFunction::Sqrt && (name == "sqrt" || name == "sqrtf")) ||
        (function == lowir::MathFunction::Sin && (name == "sin" || name == "sinf")) ||
        (function == lowir::MathFunction::Cos && (name == "cos" || name == "cosf"));
    if (!name_matches) return fail(ErrorCode::external_call, "math function name does not match allowlist");
    for (const auto& value : args)
        if (!std::holds_alternative<Scalar>(value)) return fail(ErrorCode::type, "math call requires scalar arguments");

    if (absolute) {
        const K kind = parameters[signature.first_parameter].type.kind();
        if (signature.result.kind() != kind || !integer_kind(kind) ||
            (name == "abs" && kind != K::I32) ||
            (name == "labs" && kind != K::I32 && kind != K::I64) ||
            (name == "llabs" && kind != K::I64))
            return fail(ErrorCode::type, "integer abs signature is not supported");
        if (std::get<Scalar>(args[0]).kind != kind)
            return fail(ErrorCode::type, "math argument type does not match signature");
        return signed_abs(kind, std::get<Scalar>(args[0]));
    }

    const K expected = single ? K::F32 : K::F64;
    if (signature.result.kind() != expected)
        return fail(ErrorCode::type, "math result type does not match function name");
    for (std::size_t i = 0; i < args.size(); ++i)
        if (parameters[signature.first_parameter + i].type.kind() != expected ||
            std::get<Scalar>(args[i]).kind != expected)
            return fail(ErrorCode::type, "math argument type does not match function name");

    const double x = float_value(std::get<Scalar>(args[0]));
    if (power) {
        const double y = float_value(std::get<Scalar>(args[1]));
        return float_result(expected, single ? double(::powf(float(x), float(y))) : ::pow(x, y));
    }
    double result = 0;
    if (function == lowir::MathFunction::Fabs) result = single ? double(::fabsf(float(x))) : ::fabs(x);
    else if (function == lowir::MathFunction::Sqrt) result = single ? double(::sqrtf(float(x))) : ::sqrt(x);
    else if (function == lowir::MathFunction::Sin) result = single ? double(::sinf(float(x))) : ::sin(x);
    else result = single ? double(::cosf(float(x))) : ::cos(x);
    return float_result(expected, result);
}

} } // namespace cxc::interpret
