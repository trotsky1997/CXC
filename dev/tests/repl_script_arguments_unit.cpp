// SPDX-License-Identifier: Apache-2.0
#include "../src/interpreter/repl_script_arguments.hpp"

#include <cassert>
#include <limits>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace cxc::interpret;

int main() {
    ReplScriptArguments args;
    assert(args.size() == 0);
    auto missing = args.get(0);
    assert(!missing && missing.error.code == ErrorCode::bounds);

    const std::string unicode = "\xE6\x97\xA5\xE6\x9C\xAC \xF0\x9F\x8C\x8D";
    const std::string embedded_nul("a\0b", 3);
    std::string source = "  a\t b\n ";
    assert(args.set({"", source, unicode, "\"quoted\"\\path", embedded_nul}));
    source.assign("changed");
    assert(args.size() == 5);
    auto empty = args.get(0);
    assert(empty && empty->bytes().empty());
    auto whitespace = args.get(1);
    assert(whitespace && whitespace->bytes() == "  a\t b\n ");
    auto international = args.get(2);
    assert(international && international->bytes() == unicode);
    auto quoted = args.get(3);
    assert(quoted && quoted->bytes() == "\"quoted\"\\path");
    auto nul = args.get(4);
    assert(nul && nul->bytes() == embedded_nul);
    missing = args.get(args.size());
    assert(!missing && missing.error.code == ErrorCode::bounds);
    missing = args.get(std::numeric_limits<std::size_t>::max());
    assert(!missing && missing.error.code == ErrorCode::bounds);

    // ReplText accepts arbitrary bytes, including malformed UTF-8. Its literal
    // parser handles escapes and does not enforce Unicode validity either.
    const std::string malformed("\xC0\xAF\xFF", 3);
    ReplText direct(malformed);
    auto literal = ReplText::from_literal("\"\\xFF\"");
    assert(literal && literal->size() == 1);
    assert(args.set({malformed, literal->bytes()}));
    auto raw = args.get(0);
    assert(raw && raw->bytes() == direct.bytes());
    auto escaped = args.get(1);
    assert(escaped && escaped->bytes() == literal->bytes());

    std::vector<std::string_view> many(ReplScriptArguments::max_arguments, "");
    assert(args.set(many));
    assert(args.size() == ReplScriptArguments::max_arguments);
    many.push_back("");
    auto count_error = args.set(many);
    assert(!count_error && count_error.error.code == ErrorCode::limit);
    assert(args.size() == ReplScriptArguments::max_arguments);

    std::string large(ReplScriptArguments::max_total_bytes, 'x');
    assert(args.set({large, ""}));
    auto byte_error = args.set({large, "x"});
    assert(!byte_error && byte_error.error.code == ErrorCode::limit);
    assert(args.size() == 2);
    auto saved = args.get(0);
    assert(saved && saved->bytes() == large);

    ReplScriptArguments moved(std::move(args));
    assert(args.size() == 0 && moved.size() == 2);
    assert(args.set({"replacement"}));
    args = std::move(moved);
    assert(moved.size() == 0 && args.size() == 2);
    args.reset();
    assert(args.size() == 0);
    assert(saved->bytes() == large);
    assert(args.set({"again"}));
    assert(args.set({}));
    assert(args.size() == 0);
    return 0;
}
