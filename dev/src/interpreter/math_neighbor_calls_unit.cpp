#include "math_neighbor_calls.hpp"
#include <gtest/gtest.h>
#include <cmath>
#include <limits>

namespace cxc { namespace interpret {
namespace {
using K = lowir::TypeKind;

TEST(MathNeighborCalls, RejectsArgumentCountMismatch) {
    lowir::Signature signature{};
    signature.first_parameter = 0;
    signature.parameter_count = 2;
    const std::vector<lowir::Parameter> parameters;
    const std::vector<RuntimeValue> args;
    auto result = math_neighbor_call(NeighborMathFunction::Fdim, "fdim", signature, parameters, args);
    ASSERT_FALSE(result);
    EXPECT_EQ(result.error.code, ErrorCode::malformed);
}

TEST(MathNeighborCalls, RejectsMissingParameterRange) {
    lowir::Signature signature{};
    signature.first_parameter = 1;
    signature.parameter_count = 2;
    const std::vector<lowir::Parameter> parameters(2);
    const std::vector<RuntimeValue> args(2, RuntimeValue{Scalar{}});
    auto result = math_neighbor_call(NeighborMathFunction::Nextafter, "nextafter", signature, parameters, args);
    ASSERT_FALSE(result);
    EXPECT_EQ(result.error.code, ErrorCode::malformed);
}

TEST(MathNeighborCalls, RejectsUnsupportedShape) {
    lowir::Signature signature{};
    signature.first_parameter = 0;
    signature.parameter_count = 0;
    const std::vector<lowir::Parameter> parameters;
    const std::vector<RuntimeValue> args;
    auto result = math_neighbor_call(NeighborMathFunction::Fdim, "fdim", signature, parameters, args);
    ASSERT_FALSE(result);
    EXPECT_EQ(result.error.code, ErrorCode::external_call);
}

TEST(MathNeighborCalls, RejectsMismatchedAndUnknownNames) {
    lowir::Signature signature{};
    signature.first_parameter = 0;
    signature.parameter_count = 2;
    const std::vector<lowir::Parameter> parameters(2);
    const std::vector<RuntimeValue> args(2, RuntimeValue{Scalar{}});
    for (const auto name : {"nextafter", "nextafterf", "fdiml", "fdimf_extra"}) {
        auto result = math_neighbor_call(NeighborMathFunction::Fdim, name, signature, parameters, args);
        ASSERT_FALSE(result);
        EXPECT_EQ(result.error.code, ErrorCode::external_call);
    }
    auto result = math_neighbor_call(NeighborMathFunction::Nextafter, "fdim", signature, parameters, args);
    ASSERT_FALSE(result);
    EXPECT_EQ(result.error.code, ErrorCode::external_call);
}

TEST(MathNeighborCalls, RejectsNonScalarArguments) {
    lowir::Signature signature{};
    signature.first_parameter = 0;
    signature.parameter_count = 2;
    const std::vector<lowir::Parameter> parameters(2);
    const std::vector<RuntimeValue> args{RuntimeValue{Scalar{}}, RuntimeValue{StackMark{}}};
    auto result = math_neighbor_call(NeighborMathFunction::Nextafter, "nextafterf", signature, parameters, args);
    ASSERT_FALSE(result);
    EXPECT_EQ(result.error.code, ErrorCode::type);
}

TEST(MathNeighborCalls, RejectsNonFloatingResult) {
    lowir::Signature signature{};
    signature.first_parameter = 0;
    signature.parameter_count = 2;
    const std::vector<lowir::Parameter> parameters(2);
    const std::vector<RuntimeValue> args(2, RuntimeValue{Scalar{}});
    auto result = math_neighbor_call(NeighborMathFunction::Fdim, "fdim", signature, parameters, args);
    ASSERT_FALSE(result);
    EXPECT_EQ(result.error.code, ErrorCode::type);
}

} // namespace
} } // namespace cxc::interpret
