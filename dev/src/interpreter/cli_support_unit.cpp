// SPDX-License-Identifier: Apache-2.0
#include "test_support.hpp"
#include "cli_support.hpp"
#include <limits>
#include <sstream>
namespace cxc::interpret {
using namespace test;
TEST(InterpreterCliOutput, ScalarTypeBitsAndNonFiniteValueAreRepresentable) {
    std::ostringstream integer_output;
    cli::scalar(integer_output, integer(K::I8, 0xff));
    EXPECT_NE(integer_output.str().find("\"type\":\"i8\""), std::string::npos);
    EXPECT_NE(integer_output.str().find("\"value\":-1"), std::string::npos);
    EXPECT_NE(integer_output.str().find("\"bits\":\"0xff\""), std::string::npos);
    std::ostringstream floating_output;
    cli::scalar_value(floating_output, floating(K::F64, std::numeric_limits<double>::infinity()));
    EXPECT_EQ(floating_output.str(), "\"inf\"");
}
TEST(InterpreterCliOutput, UnknownLocationsRemainNullAndMessagesAreEscaped) {
    std::ostringstream output;
    cli::error(output, {ErrorCode::syntax, "byte 4:\n\"invalid\""});
    EXPECT_NE(output.str().find("\"line\":null"), std::string::npos);
    EXPECT_NE(output.str().find("\"column\":null"), std::string::npos);
    EXPECT_NE(output.str().find("\"symbol\":null"), std::string::npos);
    EXPECT_NE(output.str().find("\"file\":null"), std::string::npos);
    EXPECT_NE(output.str().find("\\n\\\"invalid\\\""), std::string::npos);
}
TEST(InterpreterCliOutput, ActualOwnedSourceFilenameIsEscapedAndKeptWithPoint) {
    Error error{ErrorCode::uncaught_exception, "uncaught interpreted C++ exception"};
    error.source_file = "owned/\"source.cpp";
    error.location = {17, 71, 9, 0};
    std::ostringstream output; cli::error(output, error);
    EXPECT_NE(output.str().find("\"file\":\"owned/\\\"source.cpp\""), std::string::npos);
    EXPECT_NE(output.str().find("\"fileId\":17,\"line\":71,\"column\":9"), std::string::npos);
}
}

