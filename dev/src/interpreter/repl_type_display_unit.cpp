// SPDX-License-Identifier: Apache-2.0
#include "repl_type_display.hpp"

#include <cassert>
#include <gtest/gtest.h>
#include <limits>
#include <optional>
#include <string>

namespace cxc::interpret {
namespace {

void test_type_display() {
    assert(format_repl_type(std::nullopt) == "<unavailable>");
    assert(format_repl_type(K::Void) == "void");
    assert(format_repl_type(K::I32) == "i32");
    ReplVariable variable;
    variable.type = K::I32;
    variable.value = Scalar{K::Void, 0};
    assert(format_repl_binding_type(variable) == "i32");
}

void test_scalar_display() {
    assert(format_repl_scalar(Scalar{K::Void, 0}) == "void");
    assert(format_repl_scalar(Scalar{K::I32, 0}) == "0");
    assert(format_repl_scalar(Scalar{K::I32, 42}) == "42");
    const auto negative = make_integer(K::I32, static_cast<std::uint64_t>(-42));
    assert(negative);
    assert(format_repl_scalar(*negative) == "-42");
}

void test_signature_display() {
    ReplFunction function;
    function.name = "answer";
    function.result = K::I32;
    assert(format_repl_signature(function) == "fn answer() -> i32");
    function.parameters.push_back(ReplParameter{"left", K::I32});
    function.parameters.push_back(ReplParameter{"right", K::I32});
    const auto signature = format_repl_signature(function);
    assert(signature == "fn answer(left: i32, right: i32) -> i32");
    function.name = "changed";
    assert(signature == "fn answer(left: i32, right: i32) -> i32");
}

} // namespace
} // namespace cxc::interpret

TEST(ReplTypeDisplay, NativeValues) {
    cxc::interpret::test_type_display();
    cxc::interpret::test_scalar_display();
    cxc::interpret::test_signature_display();
}
