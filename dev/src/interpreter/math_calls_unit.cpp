#include "math_calls.hpp"

#include <cassert>
#include <cmath>
#include <vector>

namespace cxc { namespace interpret {
namespace {
using K = lowir::TypeKind;

void check_math_call(lowir::MathFunction function, const char* name,
                     lowir::TypeKind result_kind,
                     const std::vector<lowir::TypeKind>& argument_kinds,
                     const std::vector<RuntimeValue>& arguments,
                     double expected) {
    lowir::Signature signature{};
    signature.first_parameter = 0;
    signature.parameter_count = static_cast<std::uint32_t>(argument_kinds.size());
    signature.result = lowir::Type::scalar(result_kind);
    std::vector<lowir::Parameter> parameters;
    for (K kind : argument_kinds) {
        lowir::Parameter parameter{};
        parameter.type = lowir::Type::scalar(kind);
        parameters.push_back(parameter);
    }
    auto result = math_call(function, name, signature, parameters, arguments);
    assert(result);
    const auto* scalar = std::get_if<Scalar>(&*result);
    assert(scalar && scalar->kind == result_kind);
    assert(std::fabs(float_value(*scalar) - expected) < 0.00001);
}
}

// Called by the interpreter unit-test target; assertions exercise the public free function.
void math_calls_unit() {
    auto one = make_float(K::F64, 1.0);
    auto two = make_float(K::F64, 2.0);
    auto four = make_float(K::F32, 4.0);
    assert(one && two && four);
    check_math_call(lowir::MathFunction::Pow, "pow", K::F64, {K::F64, K::F64},
                    {RuntimeValue{*two}, RuntimeValue{*two}}, 4.0);
    check_math_call(lowir::MathFunction::Sqrt, "sqrt", K::F64, {K::F64},
                    {RuntimeValue{*four}}, 2.0);
    check_math_call(lowir::MathFunction::Cos, "cos", K::F64, {K::F64},
                    {RuntimeValue{*one}}, std::cos(1.0));
}

} } // namespace cxc::interpret
