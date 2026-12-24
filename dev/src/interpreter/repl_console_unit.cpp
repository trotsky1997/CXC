// SPDX-License-Identifier: Apache-2.0
// Exercise the actual console argument/segmentation/command path without
// introducing a second console implementation or spawning a process.
#define CXC_REPL_NO_MAIN
#include "repl_main.cpp"
#include <gtest/gtest.h>

namespace {
class ConsoleStreams {
    std::istringstream input_;
    std::ostringstream output_,error_;
    std::streambuf *previous_input_,*previous_output_,*previous_error_;
    std::ios::iostate previous_state_;
public:
    explicit ConsoleStreams(std::string source):input_(std::move(source)),
        previous_input_(std::cin.rdbuf()),previous_output_(std::cout.rdbuf()),
        previous_error_(std::cerr.rdbuf()),previous_state_(std::cin.rdstate()) {
        std::cin.clear(); std::cin.rdbuf(input_.rdbuf());
        std::cout.rdbuf(output_.rdbuf()); std::cerr.rdbuf(error_.rdbuf());
    }
    ~ConsoleStreams() {
        std::cin.rdbuf(previous_input_); std::cin.clear(previous_state_);
        std::cout.rdbuf(previous_output_); std::cerr.rdbuf(previous_error_);
    }
    std::string output() const { return output_.str(); }
    std::string error() const { return error_.str(); }
};
}

TEST(InterpreterReplConsole, ScriptTextVariablesAliasesHistoryAndResetUseNormalEntry) {
    ConsoleStreams streams(
        "using Count = int;\n"
        "std::string greeting = \"ab\";\n"
        "greeting += \"c\";\n"
        "Count count = greeting.size();\n"
        "auto byte = greeting[1];\n"
        "Count sum(Count n) { Count total = 0; for (Count i = 0; i < n; i++) { total += i; } return total; }\n"
        "sum(count);\n"
        ":vars\n:types\n:history greeting\n"
        ":reset\n:vars\n:types\n:history\n");
    const int status=run(cxc::Strings{"cxc-repl","--jsonl","--script","-"});
    EXPECT_EQ(status,0);
    EXPECT_TRUE(streams.error().empty());
    const auto output=streams.output();
    EXPECT_NE(output.find("\"name\":\"count\",\"result\":{\"type\":\"i32\",\"value\":3"),std::string::npos);
    EXPECT_NE(output.find("\"name\":\"byte\",\"result\":{\"type\":\"i32\",\"value\":98"),std::string::npos);
    EXPECT_NE(output.find("\"name\":\"greeting\",\"result\":{\"type\":\"string\",\"value\":\"abc\"}"),std::string::npos);
    EXPECT_NE(output.find("\"types\":[{\"name\":\"Count\",\"type\":\"i32\"}]"),std::string::npos);
    EXPECT_NE(output.find("greeting += \\\"c\\\";"),std::string::npos);
    EXPECT_NE(output.find("\"variables\":[]"),std::string::npos);
    EXPECT_NE(output.find("\"types\":[]"),std::string::npos);
    EXPECT_NE(output.find("\"retained\":0"),std::string::npos);
}

TEST(InterpreterReplConsole, ScriptErrorKeepsTextForTheFollowingCell) {
    ConsoleStreams streams("string text = \"kept\";\ntext[99];\ntext;\n");
    EXPECT_EQ(run(cxc::Strings{"cxc-repl","--jsonl","--script","-"}),1);
    const auto output=streams.output();
    EXPECT_NE(output.find("\"code\":\"bounds\""),std::string::npos);
    EXPECT_NE(output.find("\"result\":{\"type\":\"string\",\"value\":\"kept\"}"),std::string::npos);
}

TEST(InterpreterReplConsole, CompletionJsonCarriesActualTypesAndFunctionParameters) {
    ConsoleStreams streams(
        "using Count = int;\n"
        "Count total = 1;\n"
        "Count add(Count left, int right) { return left + right; }\n"
        ":complete Cou\n:complete tot\n:complete ad\n");
    EXPECT_EQ(run(cxc::Strings{"cxc-repl", "--jsonl", "--script", "-"}), 0);
    EXPECT_TRUE(streams.error().empty());
    const auto output = streams.output();
    EXPECT_NE(output.find("\"text\":\"Count\",\"kind\":\"type\",\"begin\":0,\"end\":3,\"type\":\"i32\""), std::string::npos);
    EXPECT_NE(output.find("\"text\":\"total\",\"kind\":\"variable\",\"begin\":0,\"end\":3,\"type\":\"i32\""), std::string::npos);
    EXPECT_NE(output.find("\"resultType\":\"i32\",\"parameters\":[{\"name\":\"left\",\"type\":\"i32\"},{\"name\":\"right\",\"type\":\"i32\"}]"), std::string::npos);
}
