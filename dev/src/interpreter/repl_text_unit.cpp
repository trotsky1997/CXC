#include "repl_text.hpp"

#include <cassert>

namespace cxc { namespace interpret {
namespace {
void repl_text_unit() {
    auto a = ReplText::from_literal("\"hello\\n\" \"world\"");
    assert(a && a->bytes() == "hello\nworld");
    assert(a->size() == 11);
    auto b = ReplText::from_literal("\"\\x00\\101\"");
    assert(b && b->size() == 2 && *b->at(0) == 0 && *b->at(1) == 'A');
    assert(b->display() == "\"\\x00\"\"A\"");
    auto c = a->concat(*b, 32);
    assert(c && c->size() == 13);
    assert(!a->at(a->size()));
    assert(!ReplText::from_literal("\"bad\\q\""));
    assert(!ReplText::from_literal("\"too long\"", 2));
    assert(!a->concat(*b, 12));

    auto raw_bytes = [](std::string_view source, std::string_view expected) {
        auto parsed = ReplText::from_literal(source, expected.size());
        assert(parsed && parsed->bytes() == expected);
        auto round = ReplText::from_literal(parsed->display(), expected.size());
        assert(round && round->bytes() == expected);
        if (!expected.empty()) assert(!ReplText::from_literal(source, expected.size() - 1));
    };
    raw_bytes("R\"()\"", "");
    raw_bytes("R\"tag(hello)tag\"", "hello");
    raw_bytes("R\"(first\nsecond\r\nthird)\"", "first\nsecond\r\nthird");
    raw_bytes("R\"q(\"quoted\" \\n \\path)q\"", "\"quoted\" \\n \\path");
    raw_bytes("R\"abc(x)\" y)ab\" z)abcd\" end)abc\"", "x)\" y)ab\" z)abcd\" end");
    raw_bytes("R\"1234567890123456(x)1234567890123456\"", "x");
    raw_bytes("\"a\\n\"R\"d(b\\n)d\"\"c\" R\"(d)\"", "a\nb\\ncd");
    raw_bytes("R\"(a)\"R\"(b)\"", "ab");
    raw_bytes(std::string("R\"(a\0b)\"", 8), std::string("a\0b", 3));
    for (const char* invalid : {
        "R", "R\"", "R\"abc", "R\"abc(x)ab\"", "R\"(unterminated", "R\"(x)\"junk",
        "R\"a b(x)a b\"", "R\"a\\b(x)a\\b\"", "R\"a\tb(x)a\tb\"",
        "R\"a\nb(x)a\nb\"", "R\"a)b(x)a)b\"", "R\"12345678901234567(x)12345678901234567\"",
        "\"ok\"R\"(bad)wrong\"", "R\"(ok)\"R", "u8R\"(x)\"", "LR\"(x)\""
    }) {
        auto parsed = ReplText::from_literal(invalid);
        assert(!parsed && parsed.error.code == ErrorCode::syntax);
    }
    auto exact = ReplText::from_literal("\"a\"R\"(bc)\"\"\\x00\"", 4);
    assert(exact && exact->bytes() == std::string("abc\0", 4));
    assert(!ReplText::from_literal("\"a\"R\"(bc)\"\"\\x00\"", 3));
    assert(!ReplText::from_literal("R\"(ab)\"R\"(cd)\"", 3));
    assert(ReplText::from_literal("R\"()\"\"\"", 0));

    auto round_trip = [](const std::string& bytes, const std::string& displayed) {
        ReplText text(bytes);
        assert(text.display() == displayed);
        auto parsed = ReplText::from_literal(text.display(), bytes.size());
        assert(parsed && parsed->size() == bytes.size() && parsed->bytes() == bytes);
        if (!bytes.empty()) assert(!ReplText::from_literal(text.display(), bytes.size() - 1));
    };
    round_trip("", "\"\"");
    for (char digit : std::string("ABCDEFabcdef0123456789")) {
        std::string bytes(1, '\0');
        bytes += digit;
        std::string displayed = "\"\\x00\"\"";
        displayed += digit;
        displayed += '"';
        round_trip(bytes, displayed);
    }
    round_trip(std::string("\x01", 1) + "F", "\"\\x01\"\"F\"");
    round_trip(std::string("\x7f", 1) + "9", "\"\\x7F\"\"9\"");
    round_trip(std::string("\0", 1) + "z", "\"\\x00z\"");
    round_trip(std::string("\0\x01\x02", 3) + "a", "\"\\x00\\x01\\x02\"\"a\"");
    round_trip(std::string("\0", 1) + "\"\\A", "\"\\x00\\\"\\\\A\"");
    round_trip("hello\n\r\t\b\f\v\a\"\\", "\"hello\\n\\r\\t\\b\\f\\v\\a\\\"\\\\\"");

    std::string all_bytes;
    for (unsigned i = 0; i < 256; ++i) all_bytes += static_cast<char>(i);
    ReplText all(all_bytes);
    auto parsed = ReplText::from_literal(all.display(), all_bytes.size());
    assert(parsed && parsed->bytes() == all_bytes);
}
struct ReplTextUnitRunner { ReplTextUnitRunner() { repl_text_unit(); } };
ReplTextUnitRunner run_repl_text_unit;
}
} } // namespace cxc::interpret
