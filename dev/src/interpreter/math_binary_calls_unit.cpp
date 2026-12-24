#include "math_binary_calls.hpp"

#include <gtest/gtest.h>

namespace cxc { namespace interpret {
namespace {
using K = lowir::TypeKind;

RuntimeValue value(K kind, double number) {
    auto scalar = make_float(kind, number);
    EXPECT_TRUE(scalar);
    return RuntimeValue{*scalar};
}

lowir::Signature signature(K kind) {
    lowir::Signature result{};
    result.first_parameter = 0;
    result.parameter_count = 2;
    result.result = lowir::Type(kind);
    return result;
}

std::vector<lowir::Parameter> parameters(K kind) {
    return {lowir::Parameter{lowir::Type(kind)}, lowir::Parameter{lowir::Type(kind)}};
}

TEST(MathBinaryCalls, EvaluatesTypedFloatFunctions) {
    struct Case { BinaryMathFunction function; const char* name; double x; double y; double expected; };
    const Case cases[] = {
        {BinaryMathFunction::Atan2, "atan2", 1.0, 1.0, 0.7853981633974483},
        {BinaryMathFunction::Hypot, "hypot", 3.0, 4.0, 5.0},
        {BinaryMathFunction::Fmod, "fmod", 5.5, 2.0, 1.5},
        {BinaryMathFunction::Remainder, "remainder", 5.5, 2.0, -0.5},
        {BinaryMathFunction::Copysign, "copysign", 2.0, -3.0, -2.0},
        {BinaryMathFunction::Fmin, "fmin", 2.0, 3.0, 2.0},
        {BinaryMathFunction::Fmax, "fmax", 2.0, 3.0, 3.0},
    };
    for (const auto& item : cases) {
        auto result = math_binary_call(item.function, item.name, signature(K::F64), parameters(K::F64),
            {value(K::F64, item.x), value(K::F64, item.y)});
        ASSERT_TRUE(result) << item.name;
        ASSERT_TRUE(std::holds_alternative<Scalar>(*result));
        EXPECT_DOUBLE_EQ(float_value(std::get<Scalar>(*result)), item.expected) << item.name;
    }
}

TEST(MathBinaryCalls, RejectsMismatchedNameAndType) {
    auto wrong_name = math_binary_call(BinaryMathFunction::Hypot, "fmin", signature(K::F64),
        parameters(K::F64), {value(K::F64, 3), value(K::F64, 4)});
    EXPECT_FALSE(wrong_name);
    EXPECT_EQ(wrong_name.error.code, ErrorCode::external_call);

    auto wrong_type = math_binary_call(BinaryMathFunction::Hypot, "hypotf", signature(K::F32),
        parameters(K::F32), {value(K::F64, 3), value(K::F64, 4)});
    EXPECT_FALSE(wrong_type);
    EXPECT_EQ(wrong_type.error.code, ErrorCode::type);
}

TEST(MathBinaryCalls, RejectsMalformedArgumentCount) {
    auto result = math_binary_call(BinaryMathFunction::Hypot, "hypot", signature(K::F64),
        parameters(K::F64), {value(K::F64, 3)});
    EXPECT_FALSE(result);
    EXPECT_EQ(result.error.code, ErrorCode::malformed);
}
}
} } // namespace cxc::interpret
