#include "lex/post_token_writer.h"
#include "support/pptoken_io.h"

int main(int argc, char** argv) {
    PostTokenWriter out(cxc::support::byte_output::stdout_sink());
    if (argc == 2 && argv[1][0] == 'f') {
        std::string full;
        full.resize(65535, 'q');
        if (out.write_line(full)) return 1;
        if (out.write_line("ignored")) return 2;
        PostToken t{};
        t.kind = PostTokenKind::EndOfFile;
        if (out.write(t) || out.flush()) return 3;
        return 42; // actual /dev/full must deliver a failing syscall
    }
    if (argc == 2 && argv[1][0] == 't') {
        std::string full;
        full.resize(65535, 'q');
        if (!out.write_line(full)) return 4;
        if (!out.write_line("tail")) return 5;
        return 42; // destructor writes remaining 5 bytes
    }
    const unsigned char integer[] = {42,0,0,0};
    const unsigned char floating[] = {0,0,0x80,0x3F};
    const unsigned char character[] = {'x'};
    const unsigned char string_value[] = {'x',0};
    const unsigned char bitint[] = {12,0};
    const char spelling[] = {'a', '\0', static_cast<char>(0xE9)};
    PostToken t{};
    t.kind = PostTokenKind::Simple;
    t.simple = TokenKind::KW_INT;
    t.source = TokenSpelling{"int", 3};
    if (!out.write(t)) return 6;
    t.kind = PostTokenKind::Identifier;
    t.source = TokenSpelling{"caf\xC3\xA9",5};
    if (!out.write(t)) return 7;
    t.kind = PostTokenKind::Literal;
    t.form = LiteralForm::Integer;
    t.type = FundamentalType::Int;
    t.source = TokenSpelling{"42",2};
    t.data = integer; t.size = 4;
    if (!out.write(t)) return 8;
    t.form = LiteralForm::Floating;
    t.type = FundamentalType::Float;
    t.source = TokenSpelling{"1.0f",4};
    t.data = floating;
    if (!out.write(t)) return 9;
    t.form = LiteralForm::Character;
    t.type = FundamentalType::Char;
    t.source = TokenSpelling{"'x'",3};
    t.data = character; t.size = 1;
    if (!out.write(t)) return 10;
    t.multicharacter = true;
    t.source = TokenSpelling{"'xy'",4};
    if (!out.write(t)) return 11;
    t.multicharacter = false;
    t.form = LiteralForm::String;
    t.source = TokenSpelling{"\"x\"",3};
    t.data = string_value; t.elements = 2; t.size = 2;
    if (!out.write(t)) return 12;
    t.form = LiteralForm::Imaginary;
    t.type = FundamentalType::Float;
    t.source = TokenSpelling{"1.0fi",5};
    t.data = floating; t.size = 4;
    if (!out.write(t)) return 13;
    t.form = LiteralForm::BitInt;
    t.type = FundamentalType::UnsignedInt;
    t.source = TokenSpelling{"12uwb",5};
    t.data = bitint; t.elements = 11; t.size = 2;
    if (!out.write(t)) return 14;
    t.type = FundamentalType::Int;
    t.source = TokenSpelling{"12wb",4};
    if (!out.write(t)) return 15;
    t.kind = PostTokenKind::UserDefinedLiteral;
    t.form = LiteralForm::Integer;
    t.source = TokenSpelling{"42_u",4};
    t.ud_suffix = TokenSpelling{"_u",2};
    if (!out.write(t)) return 16;
    t.form = LiteralForm::Floating;
    t.source = TokenSpelling{"1.0_u",5};
    if (!out.write(t)) return 17;
    t.form = LiteralForm::Character;
    t.type = FundamentalType::Char;
    t.source = TokenSpelling{"'x'_u",5};
    t.data = character; t.size = 1;
    if (!out.write(t)) return 18;
    t.form = LiteralForm::String;
    t.source = TokenSpelling{"\"x\"_u",5};
    t.data = string_value; t.elements = 2; t.size = 2;
    if (!out.write(t)) return 19;
    t.kind = PostTokenKind::Invalid;
    t.source = TokenSpelling{spelling,3};
    if (!out.write(t)) return 20;
    if (!out.write_line(std::string(spelling,3))) return 21;
    t.kind = PostTokenKind::EndOfFile;
    if (!out.write(t) || !out.flush()) return 22;
    return 42;
}
