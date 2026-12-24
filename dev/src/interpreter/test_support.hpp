// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "engine.hpp"
#include "repl.hpp"
#include "lowir/text_reader.h"
#include <gtest/gtest.h>
#include <string_view>

namespace cxc::interpret::test {
using K = lowir::TypeKind;
inline Scalar integer(K kind, std::uint64_t bits) { return {kind, bits & integer_mask(kind)}; }
inline Scalar floating(K kind, double value) {
    auto result = make_float(kind, value);
    EXPECT_TRUE(result) << result.error.message;
    return result ? *result : Scalar{};
}
struct Parsed {
    lowir::Program program;
    std::string error;
    bool read;
    explicit Parsed(std::string_view text)
        : read(lowir::read_program_text(program, std::string(text), "interpreter_unit.lowir", error)) {}
};
inline const lowir::FunctionBody& body(const lowir::Program& program, std::size_t function=0) {
    return *program.functions.at(function).body;
}
inline const Scalar* scalar(const Result<Execution>& execution) {
    return execution ? std::get_if<Scalar>(&execution->returned) : nullptr;
}
inline Result<Scalar> expression(std::string_view source, Lookup lookup={}, Invoke invoke={}) {
    auto tokens = lex_repl(source);
    if (!tokens) return Result<Scalar>::failure(tokens.error);
    if (!lookup) lookup = [](std::string_view) {
        return Result<Scalar>::failure(ErrorCode::missing_symbol, "unknown test variable");
    };
    if (!invoke) invoke = [](std::string_view, const std::vector<Scalar>&) {
        return Result<Scalar>::failure(ErrorCode::missing_symbol, "unknown test function");
    };
    return evaluate_expression(*tokens, 0, tokens->size()-1, lookup, invoke);
}
}

