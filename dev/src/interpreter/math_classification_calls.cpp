#include "math_classification_calls.hpp"

#include <cmath>

namespace cxc { namespace interpret {
namespace {
using K = lowir::TypeKind;

enum class Operation { Fdim, Fmax, Fmin, Signbit, Unsupported };

Operation operation(std::string_view name) {
    if (name == "fdim" || name == "fdimf") return Operation::Fdim;
    if (name == "fmax" || name == "fmaxf") return Operation::Fmax;
    if (name == "fmin" || name == "fminf") return Operation::Fmin;
    if (name == "signbit") return Operation::Signbit;
    return Operation::Unsupported;
}

bool single_name(std::string_view name) {
    return name == "fdimf" || name == "fmaxf" || name == "fminf";
}

template<class T>
T evaluate(Operation op, T x, T y) {
    if (op == Operation::Fdim) return std::fdim(x, y);
    if (std::isnan(x)) return y;
    if (std::isnan(y)) return x;
    if (x == T(0) && y == T(0)) {
        const bool negative = op == Operation::Fmin
            ? (std::signbit(x) || std::signbit(y))
            : (std::signbit(x) && std::signbit(y));
        return std::copysign(T(0), negative ? T(-1) : T(1));
    }
    return op == Operation::Fmin ? std::fmin(x, y) : std::fmax(x, y);
}
}

Result<Scalar> math_classification_scalar(std::string_view name, Scalar x,
    std::optional<Scalar> y, K result_kind) {
    using R = Result<Scalar>;
    const auto op = operation(name);
    if (op == Operation::Unsupported)
        return R::failure(ErrorCode::unsupported, "unsupported numeric host call");
    if ((op == Operation::Signbit) == y.has_value())
        return R::failure(ErrorCode::external_call, "numeric host call has wrong arity");
    if (x.kind != K::F32 && x.kind != K::F64)
        return R::failure(ErrorCode::type, "numeric host call requires floating arguments");
    if (op == Operation::Signbit) {
        if (!integer_kind(result_kind))
            return R::failure(ErrorCode::type, "signbit requires an integer result");
        return make_integer(result_kind, std::signbit(float_value(x)) ? 1 : 0);
    }
    const K expected = single_name(name) ? K::F32 : K::F64;
    if (x.kind != expected || y->kind != expected || result_kind != expected)
        return R::failure(ErrorCode::type, "numeric host call type does not match function name");
    const double a = float_value(x);
    const double b = float_value(*y);
    if (expected == K::F32)
        return make_float(expected, double(evaluate(op, float(a), float(b))));
    return make_float(expected, evaluate(op, a, b));
}

Result<RuntimeValue> math_classification_call(std::string_view name,
    const lowir::Signature& signature,
    const std::vector<lowir::Parameter>& parameters,
    const std::vector<RuntimeValue>& arguments) {
    using R = Result<RuntimeValue>;
    const auto op = operation(name);
    if (op == Operation::Unsupported)
        return R::failure(ErrorCode::unsupported, "unsupported numeric host call");
    const std::size_t first = signature.first_parameter;
    const std::size_t count = signature.parameter_count;
    if (count != arguments.size() || first > parameters.size() ||
        count > parameters.size() - first)
        return R::failure(ErrorCode::malformed, "numeric host call arguments do not match signature");
    if (count != (op == Operation::Signbit ? 1u : 2u))
        return R::failure(ErrorCode::external_call, "numeric host call has wrong arity");
    for (std::size_t i = 0; i < count; ++i) {
        const auto* scalar = std::get_if<Scalar>(&arguments[i]);
        if (!scalar || scalar->kind != parameters[first + i].type.kind())
            return R::failure(ErrorCode::type, "numeric host call argument type mismatch");
    }
    std::optional<Scalar> y;
    if (count == 2) y = std::get<Scalar>(arguments[1]);
    auto result = math_classification_scalar(name, std::get<Scalar>(arguments[0]),
        y, signature.result.kind());
    if (!result) return R::failure(result.error);
    return R::success(RuntimeValue{*result});
}

} } // namespace cxc::interpret
