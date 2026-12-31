// SPDX-License-Identifier: Apache-2.0
#include "lex/post_tokenizer.h"
#include "preprocess/preprocessor.h"
#include <initializer_list>
#include <iostream>
#include <sstream>
#include <string>

namespace {
using Kind = PostTokenKind;
struct Expected {
    Kind kind;
    unsigned begin, end;
    const char* spelling;
    const char* suffix = "";
};

std::string text(TokenSpelling s) {
    return s.length ? std::string(s.text, s.length) : std::string();
}

// Use the production cursor. A vector of stable pp-tokens would hide lookahead
// overwriting the first token, including when the lookahead is EOF.
int check(const char* name, const std::string& source, std::initializer_list<Expected> expected) {
    std::istringstream input(source);
    PreprocessorOptions options;
    options.cxx_edition = 29;
    options.literals = HostedNumberDialect(29);
    options.strict = true;
    Preprocessor pp(options, "unit.cpp", &input);
    PostTokenizer post(pp, &pp.identifiers(), options.literals, options.target, false, 29);
    post.set_source_positions(pp, false, false);
    int errors = 0;
    for (const auto& e : expected) {
        const auto& token = post.next();
        if (token.kind != e.kind || token.begin != e.begin || token.end != e.end ||
            text(token.source) != e.spelling || text(token.ud_suffix) != e.suffix) {
            std::cerr << name << " expected " << e.spelling << " [" << e.begin << "," << e.end
                      << ") got " << text(token.source) << " [" << token.begin << "," << token.end
                      << ") suffix " << text(token.ud_suffix) << "\n";
            ++errors;
        }
    }
    if (post.next().kind != Kind::EndOfFile) {
        std::cerr << name << " expected EOF\n";
        ++errors;
    }
    return errors;
}
} // namespace

int main() {
    int errors = 0;
    errors += check("linkage", "extern \"C++\" {", {
        {Kind::Simple, 0, 6, "extern"}, {Kind::Literal, 7, 12, "\"C++\""}, {Kind::Simple, 13, 14, "{"}});
    errors += check("concat", "x = \"ab\"   \"cd\"\n \"e\";", {
        {Kind::Identifier, 0, 1, "x"}, {Kind::Simple, 2, 3, "="},
        {Kind::Literal, 4, 20, "\"ab\" \"cd\" \"e\""}, {Kind::Simple, 20, 21, ";"}});
    errors += check("end", "  \"end\" \"!\"", {{Kind::Literal, 2, 11, "\"end\" \"!\""}});
    errors += check("suffix", "\"x\"_tag + 42;", {
        {Kind::UserDefinedLiteral, 0, 7, "\"x\"_tag", "_tag"}, {Kind::Simple, 8, 9, "+"},
        {Kind::Literal, 10, 12, "42"}, {Kind::Simple, 12, 13, ";"}});
    errors += check("concat-suffix", "\"z\"  \"q\"_tag;", {
        {Kind::UserDefinedLiteral, 0, 12, "\"z\" \"q\"_tag", "_tag"}, {Kind::Simple, 12, 13, ";"}});
    // The empty string retains the original pp-token extent. The split
    // identifier has its own range starting immediately after the quotes.
    errors += check("operator-adjacent", "operator\"\"_name()", {
        {Kind::Simple, 0, 8, "operator"}, {Kind::Literal, 8, 15, "\"\""},
        {Kind::Identifier, 10, 15, "_name"}, {Kind::Simple, 15, 16, "("}, {Kind::Simple, 16, 17, ")"}});
    errors += check("operator-spaced", "operator \"\" _name()", {
        {Kind::Simple, 0, 8, "operator"}, {Kind::Literal, 9, 11, "\"\""},
        {Kind::Identifier, 12, 17, "_name"}, {Kind::Simple, 17, 18, "("}, {Kind::Simple, 18, 19, ")"}});
    errors += check("ordinary", "int a = 0;", {
        {Kind::Simple, 0, 3, "int"}, {Kind::Identifier, 4, 5, "a"}, {Kind::Simple, 6, 7, "="},
        {Kind::Literal, 8, 9, "0"}, {Kind::Simple, 9, 10, ";"}});
    return errors != 0;
}
