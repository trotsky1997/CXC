#include "../src/gpu_compile/simple_quoted_runs.hpp"

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

using namespace cxc::gpu_compile;

namespace {

void expect_runs(const std::string& source, const std::vector<SimpleQuotedRun>& expected) {
    const auto lexical = lexical_state_columns_cpu(source, 16);
    assert(lexical);
    const auto cpu = simple_quoted_runs_cpu(source, lexical.value);
    assert(cpu && cpu.used == Device::cpu);
    assert(cpu.value.runs == expected);
    const auto automatic = simple_quoted_runs(source, lexical.value, Device::automatic);
    assert(automatic);
    assert(automatic.value.runs == expected);
}

void test_adjacent_and_prefixes() {
    expect_runs("", {});
    expect_runs("\"\"''\"a\"\"b\"'x'", {{0, 2}, {2, 4}, {4, 7}, {7, 10}, {10, 13}});
    const std::string source = "u8\"hi\"_tag L'x' U\"ok\"";
    expect_runs(source, {{2, 6}, {12, 15}, {17, 21}});
}

void test_comments_and_escapes() {
    const std::string source = "// \"no\"\n/* 'no' */ \"a\\\"b\" \"yes\"";
    const auto begin = source.find("\"yes\"");
    expect_runs(source, {{static_cast<std::uint32_t>(begin),
                          static_cast<std::uint32_t>(begin + 5)}});
    expect_runs("\"unterminated", {});
    expect_runs("'a\\'b'", {});
    expect_runs("\"a\rb\"", {});
    expect_runs("\"a\nb\"", {});
    expect_runs("\"a?b\"", {});
    expect_runs(std::string("\"a\0b\"", 5), {});
    expect_runs(std::string("\"a\x80" "b\""), {});
}

void test_raw_limit() {
    const std::string source = "\"ok\" R\"tag(raw \"fake\")tag\" \"later\"";
    expect_runs(source, {{0, 4}});

    LexicalStateColumns columns;
    const std::string colored = "\"a\" \"b\"";
    columns.states = {LexicalState::string_literal, LexicalState::string_literal,
                      LexicalState::string_literal, LexicalState::normal,
                      LexicalState::string_literal, LexicalState::string_literal,
                      LexicalState::string_literal};
    columns.unsupported.push_back({LexicalUnsupportedKind::raw_string_literal, 5});
    const auto result = simple_quoted_runs_cpu(colored, columns);
    assert(result);
    assert((result.value.runs == std::vector<SimpleQuotedRun>{{0, 3}}));
}

void test_long_and_block_boundaries() {
    const std::string source = std::string(15, ' ') + "\"" + std::string(1025, 'a') + "\"\"b\"";
    expect_runs(source, {{15, 1042}, {1042, 1045}});
    const std::string crossing = std::string(255, ' ') + "'x'";
    expect_runs(crossing, {{255, 258}});
}

void test_mixed_coloring() {
    const std::string source = "\"a\" \"b\"";
    const auto lexical = lexical_state_columns_cpu(source, 2);
    assert(lexical);
    auto mixed = lexical.value;
    mixed.states[1] = LexicalState::block_comment;
    const auto result = simple_quoted_runs_cpu(source, mixed);
    assert(result);
    assert((result.value.runs == std::vector<SimpleQuotedRun>{{4, 7}}));

    // A quote marked as a comment cannot start a hint.
    mixed = lexical.value;
    mixed.states[4] = LexicalState::line_comment;
    const auto comment = simple_quoted_runs_cpu(source, mixed);
    assert(comment);
    assert((comment.value.runs == std::vector<SimpleQuotedRun>{{0, 3}}));
}

void test_invalid_inputs() {
    LexicalStateColumns empty;
    const auto mismatch = simple_quoted_runs_cpu("x", empty);
    assert(!mismatch && mismatch.value.runs.empty());
    assert(!simple_quoted_runs_gpu("x", empty));
    assert(!simple_quoted_runs("x", empty, Device::automatic));
    assert(!simple_quoted_runs("", empty, static_cast<Device>(-1)));
}

} // namespace

int main() {
    test_adjacent_and_prefixes();
    test_comments_and_escapes();
    test_raw_limit();
    test_long_and_block_boundaries();
    test_mixed_coloring();
    test_invalid_inputs();
}
