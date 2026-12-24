#include "ctype_calls.hpp"

#include <gtest/gtest.h>
#include <cstdint>
#include <vector>

namespace cxc { namespace interpret {
namespace {
using K = lowir::TypeKind;

lowir::Signature ctype_signature() {
    lowir::Signature signature{};
    signature.first_parameter = 0;
    signature.parameter_count = 1;
    signature.result = lowir::Type::scalar(K::I32);
    return signature;
}

std::vector<lowir::Parameter> ctype_parameters() {
    lowir::Parameter parameter{};
    parameter.type = lowir::Type::scalar(K::I32);
    return {parameter};
}

RuntimeValue ctype_integer(int value) {
    return Scalar{K::I32, static_cast<std::uint32_t>(value)};
}

TEST(CtypeCalls, AsciiAndEof) {
    const auto signature = ctype_signature();
    const auto parameters = ctype_parameters();
    for (int c = -1; c <= 255; ++c) {
        const bool upper = c >= 65 && c <= 90;
        const bool lower = c >= 97 && c <= 122;
        const bool digit = c >= 48 && c <= 57;
        const bool graph = c >= 33 && c <= 126;
        struct Case { const char* name; int expected; };
        const Case cases[] = {
            {"isalpha", upper || lower}, {"isalnum", upper || lower || digit},
            {"isdigit", digit},
            {"isxdigit", digit || (c >= 65 && c <= 70) || (c >= 97 && c <= 102)},
            {"isspace", (c >= 9 && c <= 13) || c == 32},
            {"isblank", c == 9 || c == 32},
            {"isprint", c >= 32 && c <= 126}, {"isgraph", graph},
            {"ispunct", graph && !upper && !lower && !digit},
            {"iscntrl", (c >= 0 && c <= 31) || c == 127},
            {"islower", lower}, {"isupper", upper},
            {"tolower", upper ? c + 32 : c}, {"toupper", lower ? c - 32 : c}
        };
        for (const auto& item : cases) {
            SCOPED_TRACE(item.name);
            SCOPED_TRACE(c);
            auto result = ctype_call(item.name, signature, parameters, {ctype_integer(c)});
            ASSERT_TRUE(result) << result.error.message;
            const auto* scalar = std::get_if<Scalar>(&*result);
            ASSERT_NE(scalar, nullptr);
            EXPECT_EQ(scalar->kind, K::I32);
            EXPECT_EQ(signed_value(*scalar), item.expected);
        }
    }
}

TEST(CtypeCalls, RejectsInvalidCalls) {
    auto signature = ctype_signature();
    auto parameters = ctype_parameters();
    auto result = ctype_call("unknown", signature, parameters, {ctype_integer(0)});
    ASSERT_FALSE(result);
    EXPECT_EQ(result.error.code, ErrorCode::unsupported);
    for (int c : {-2, 256, 1000}) {
        result = ctype_call("isalpha", signature, parameters, {ctype_integer(c)});
        ASSERT_FALSE(result);
        EXPECT_EQ(result.error.code, ErrorCode::bounds);
    }
    result = ctype_call("isalpha", signature, parameters, {});
    ASSERT_FALSE(result);
    EXPECT_EQ(result.error.code, ErrorCode::type);
    result = ctype_call("isalpha", signature, parameters, {RuntimeValue{Scalar{K::F64, 0}}});
    ASSERT_FALSE(result);
    EXPECT_EQ(result.error.code, ErrorCode::type);
    parameters[0].type = lowir::Type::scalar(K::F64);
    result = ctype_call("isalpha", signature, parameters, {ctype_integer(0)});
    ASSERT_FALSE(result);
    EXPECT_EQ(result.error.code, ErrorCode::type);
    parameters = ctype_parameters();
    signature.result = lowir::Type::scalar(K::F64);
    result = ctype_call("isalpha", signature, parameters, {ctype_integer(0)});
    ASSERT_FALSE(result);
    EXPECT_EQ(result.error.code, ErrorCode::type);
    signature = ctype_signature();
    signature.first_parameter = 1;
    result = ctype_call("isalpha", signature, parameters, {ctype_integer(0)});
    ASSERT_FALSE(result);
    EXPECT_EQ(result.error.code, ErrorCode::malformed);
}
}
} } // namespace cxc::interpret
