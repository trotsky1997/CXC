#include "math_special_calls.hpp"

#include <cmath>
#include <gtest/gtest.h>

namespace cxc { namespace interpret {
namespace {
using K = lowir::TypeKind;

struct Case {
    SpecialMathFunction function;
    const char* name;
    double (*expected)(double);
};

double expected_erf(double x) { return std::erf(x); }
double expected_erfc(double x) { return std::erfc(x); }
double expected_tgamma(double x) { return std::tgamma(x); }
double expected_lgamma(double x) { return std::lgamma(x); }

lowir::Signature signature(K kind) {
    lowir::Signature result{};
    result.boundary.arity = ir_model::CAM_FIXED;
    result.parameter_count = 1;
    result.first_parameter = 0;
    result.result = lowir::Type{kind};
    return result;
}

TEST(MathSpecialCalls, EvaluatesSupportedFloatAndDoubleSpellings) {
    const Case cases[] = {
        {SpecialMathFunction::Erf, "erf", expected_erf},
        {SpecialMathFunction::Erfc, "erfc", expected_erfc},
        {SpecialMathFunction::Tgamma, "tgamma", expected_tgamma},
        {SpecialMathFunction::Lgamma, "lgamma", expected_lgamma},
    };
    for (const auto& item : cases) {
        for (bool single : {false, true}) {
            const K kind = single ? K::F32 : K::F64;
            const std::string name = std::string(item.name) + (single ? "f" : "");
            const auto sig = signature(kind);
            const std::vector<lowir::Parameter> params{{lowir::Type{kind}}};
            const auto arg = make_float(kind, 2.0);
            ASSERT_TRUE(arg);
            const std::vector<RuntimeValue> args{RuntimeValue{*arg}};
            auto result = math_special_call(item.function, name, sig, params, args);
            ASSERT_TRUE(result) << name;
            ASSERT_TRUE(std::holds_alternative<Scalar>(*result));
            const auto scalar = std::get<Scalar>(*result);
            EXPECT_EQ(scalar.kind, kind);
            EXPECT_DOUBLE_EQ(float_value(scalar), item.expected(2.0));
        }
    }
}

TEST(MathSpecialCalls, RejectsNameTypeAndArityMismatch) {
    const auto sig = signature(K::F64);
    const std::vector<lowir::Parameter> params{{lowir::Type{K::F64}}};
    const auto arg = make_float(K::F64, 1.0);
    ASSERT_TRUE(arg);
    const std::vector<RuntimeValue> args{RuntimeValue{*arg}};
    EXPECT_FALSE(math_special_call(SpecialMathFunction::Erf, "erff", sig, params, args));
    EXPECT_FALSE(math_special_call(SpecialMathFunction::Erf, "erf", sig, params, {}));
    EXPECT_FALSE(math_special_call(SpecialMathFunction::Erfc, "erf", sig, params, args));
}

} } // namespace cxc::interpret
