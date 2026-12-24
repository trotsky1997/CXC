#include "math_round_calls.hpp"

#include <cmath>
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

bool supported_name(std::string_view name) {
    return name == "ceil" || name == "ceilf" ||
        name == "floor" || name == "floorf" ||
        name == "trunc" || name == "truncf" ||
        name == "round" || name == "roundf" ||
        name == "nearbyint" || name == "nearbyintf";
}
}

Ret math_round_call(std::string_view name, const lowir::Signature& signature,
    const std::vector<lowir::Parameter>& parameters,
    const std::vector<RuntimeValue>& args) {
    if (!supported_name(name))
        return fail(ErrorCode::external_call, "unsupported rounding function name");
    if (signature.parameter_count != 1 || args.size() != 1 ||
        parameters.size() < std::size_t(signature.first_parameter) + signature.parameter_count)
        return fail(ErrorCode::malformed, "rounding call arguments do not match signature");
    if (!std::holds_alternative<Scalar>(args[0]))
        return fail(ErrorCode::type, "rounding call requires a scalar argument");

    const bool single = name.back() == 'f';
    const K expected = single ? K::F32 : K::F64;
    if (signature.result.kind() != expected ||
        parameters[signature.first_parameter].type.kind() != expected ||
        std::get<Scalar>(args[0]).kind != expected)
        return fail(ErrorCode::type, "rounding argument and result types must match function name");

    const double input = float_value(std::get<Scalar>(args[0]));
    double result;
    if (name == "ceil" || name == "ceilf")
        result = single ? double(::ceilf(float(input))) : ::ceil(input);
    else if (name == "floor" || name == "floorf")
        result = single ? double(::floorf(float(input))) : ::floor(input);
    else if (name == "trunc" || name == "truncf")
        result = single ? double(::truncf(float(input))) : ::trunc(input);
    else if (name == "round" || name == "roundf")
        result = single ? double(::roundf(float(input))) : ::round(input);
    else
        result = single ? double(::nearbyintf(float(input))) : ::nearbyint(input);

    return float_result(expected, result);
}

} } // namespace cxc::interpret
