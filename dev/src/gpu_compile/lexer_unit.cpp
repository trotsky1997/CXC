#include "preprocess/lexer/pp_lexer.h"
#include <stdexcept>
#include <string>

namespace {
void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}
std::string spelling(const PPToken& token) { return std::string(token.spelling, token.length); }
void physical_source() {
    const SourceBuffer source("name123  42\r\nnext\n");
    PPLexer cpu(source);
    require(cpu.classified_byte_count() == 0, "default CPU must retain the normal lexer path");
    PPLexerOptions options;
    options.compile_device = cxc::gpu_compile::Device::automatic;
    PPLexer lexer(source, options);
    require(lexer.classified_byte_count() == source.size(), "auto must consume one classification image");
    require(lexer.next().kind == PPTokenKind::Identifier, "identifier stage");
    require(lexer.next().kind == PPTokenKind::WhitespaceSequence, "whitespace stage");
    const auto& number = lexer.next();
    require(spelling(number) == "42" && number.begin == 9 && number.end == 11, "number physical offsets");
    require(lexer.next().kind == PPTokenKind::WhitespaceSequence, "CR remains native whitespace");
    require(lexer.next().kind == PPTokenKind::NewLine, "physical newline");
    require(spelling(lexer.next()) == "next", "identifier after newline");
    require(lexer.next().kind == PPTokenKind::NewLine, "trailing newline");
    require(lexer.next().kind == PPTokenKind::EndOfFile, "end of source");
}
void translated_source() {
    const SourceBuffer source("iden\\\ntifier42 0x1p+3\n");
    PPLexerOptions options;
    options.compile_device = cxc::gpu_compile::Device::automatic;
    options.binary_exponents = true;
    PPLexer lexer(source, options);
    const auto& identifier = lexer.next();
    require(spelling(identifier) == "identifier42" && identifier.begin == 0 && identifier.end == 14, "phase-two splice stays source-owned");
    lexer.next();
    require(spelling(lexer.next()) == "0x1p+3", "pp-number exponent remains native grammar");
    const auto pasted = SourceBuffer::ForTokenText("a123");
    options.token_text = true;
    PPLexer paste(pasted, options);
    require(paste.classified_byte_count() == 0, "macro-paste spelling remains CPU native");
    require(spelling(paste.next()) == "a123", "macro-paste token");
}
void ordinary_run_hints() {
    const SourceBuffer source("abcdef123 /* a comment */ next\n// line\nlast123\n");
    PPLexerOptions options;
    options.compile_device=cxc::gpu_compile::Device::automatic;
    PPLexer lexer(source,options);
    require(lexer.identifier_hint_count()>0,"native lexer consumes source identifier runs");
    require(spelling(lexer.next())=="abcdef123","ordinary identifier remains a source token");
    require(lexer.next().kind==PPTokenKind::WhitespaceSequence,"ordinary block comment remains whitespace");
    require(spelling(lexer.next())=="next","source resumes after block comment");
    require(lexer.next().kind==PPTokenKind::NewLine,"newline after identifier");
    require(lexer.next().kind==PPTokenKind::WhitespaceSequence,"line comment retains original lexical behavior");
    require(lexer.next().kind==PPTokenKind::NewLine,"line comment does not consume newline");
    require(spelling(lexer.next())=="last123","source resumes after line comment");
}
void simple_quoted_hints() {
    const SourceBuffer source(R"src(u8"alpha"_id 'x' """" "escaped\n" R"tag(payload)tag")src");
    PPLexerOptions options;
    options.compile_device = cxc::gpu_compile::Device::automatic;
    PPLexer lexer(source, options);
    require(lexer.simple_quoted_hint_count() >= 4, "ordinary literal hints are available");
    auto literal = lexer.next();
    require(literal.kind == PPTokenKind::UserDefinedStringLiteral && spelling(literal) == "u8\"alpha\"_id", "prefixed literal keeps suffix");
    require(literal.begin == 0 && literal.end == 12, "prefixed literal physical source range");
    require(lexer.next().kind == PPTokenKind::WhitespaceSequence, "literal spacing");
    require(spelling(lexer.next()) == "'x'", "plain character literal");
    require(lexer.next().kind == PPTokenKind::WhitespaceSequence, "literal spacing");
    require(spelling(lexer.next()) == "\"\"", "first adjacent empty literal");
    require(spelling(lexer.next()) == "\"\"", "second adjacent empty literal");
    require(lexer.next().kind == PPTokenKind::WhitespaceSequence, "literal spacing");
    require(spelling(lexer.next()) == "\"escaped\\n\"", "escaped literal stays on native path");
    require(lexer.next().kind == PPTokenKind::WhitespaceSequence, "literal spacing");
    require(spelling(lexer.next()) == "R\"tag(payload)tag\"", "raw literal stays on native path");
}
void explicit_gpu_boundary() {
#ifndef CXC_GPU_CUDA
    const SourceBuffer source("name\n");
    PPLexerOptions options;
    options.compile_device = cxc::gpu_compile::Device::gpu;
    bool unavailable = false;
    try { PPLexer lexer(source, options); }
    catch (const SourceError& error) { unavailable = std::string(error.what()).find("GPU backend unavailable") != std::string::npos; }
    require(unavailable, "explicit GPU cannot silently fall back in a CPU-only compiler");
#endif
}
}
int main() { physical_source(); translated_source(); ordinary_run_hints(); simple_quoted_hints(); explicit_gpu_boundary(); }
