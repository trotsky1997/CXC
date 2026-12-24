// SPDX-License-Identifier: Apache-2.0
// Source-only unit: real preprocessing and parser name locations, no host
// source reread and no inferred offset from a line/column or entity name.
#include "preprocess/preprocessor.h"
#include "sema/editor_facts_dump.h"
#include "sema/editor_location.h"
#include "sema/editor_walk.h"
#include "sema/semantic_graph.h"
#include "syntax/parser.h"

#include <cstdlib>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace {
template<class T> void require(const T& value) { if (!static_cast<bool>(value)) std::abort(); }
PreprocessorOptions options() {
    PreprocessorOptions result; result.cxx_edition = 23; result.strict = true;
    return result;
}
struct Tokens {
    std::istringstream input;
    Preprocessor processor;
    std::vector<PPToken> values;
    explicit Tokens(const std::string& source, PreprocessorOptions configuration = options())
        : input(source), processor(configuration, "identifier.cpp", &input) {
        for (;;) {
            PPToken token = processor.next();
            if (token.kind == PPTokenKind::EndOfFile) break;
            values.push_back(token);
        }
    }
    const PPToken& identifier(const std::string& name, unsigned occurrence = 0) const {
        for (const PPToken& token : values)
            if (token.kind == PPTokenKind::Identifier && token.identifier &&
                std::string(token.identifier->spelling, token.identifier->length) == name) {
                if (occurrence == 0) return token;
                --occurrence;
            }
        std::abort();
    }
    sema::EditorLocation location(const std::string& name, unsigned occurrence = 0) const {
        return sema::editor_identifier_location(processor, identifier(name, occurrence).begin, name);
    }
};
void physical_bytes_and_owned_source() {
    const std::string text = "\xEF\xBB\xBFint amount;\r\nint other = amount;\n";
    Tokens tokens(text);
    auto declaration = tokens.location("amount");
    require(declaration.hasPoint && declaration.column == 5 && declaration.line == 1);
    require(declaration.extent == sema::EditorExtent::ByteRange);
    require(declaration.source.file == "identifier.cpp" && declaration.source.beginByte == text.find("amount"));
    require(declaration.source.endByte == declaration.source.beginByte + 6);
    auto reference = tokens.location("amount", 1);
    require(reference.source.beginByte == text.rfind("amount"));
    require(text.substr(reference.source.beginByte, reference.source.endByte - reference.source.beginByte) == "amount");
    require(sema::editor_identifier_location(tokens.processor, tokens.identifier("amount").begin,
        "different").extent == sema::EditorExtent::Unknown);
    require(sema::editor_identifier_location(tokens.processor, tokens.identifier("amount").begin + 1,
        "mount").extent == sema::EditorExtent::Unknown);
    // UTF-8 width is a byte extent, not a character count.
    Tokens unicode("int caf\xC3\xA9;\n");
    auto range = unicode.location("caf\xC3\xA9");
    require(range.source.beginByte == 4 && range.source.endByte == 9);
}
void expansions_and_translations_keep_points() {
    Tokens self("#define same same\nint same;\n");
    require(self.location("same").hasPoint);
    require(self.location("same").extent == sema::EditorExtent::Unknown);
    Tokens argument("#define ID(x) x\nint ID(argument);\n");
    require(argument.location("argument").extent == sema::EditorExtent::Unknown);
    Tokens paste("#define CAT(a,b) a ## b\nint CAT(join,ed);\n");
    require(paste.location("joined").extent == sema::EditorExtent::Unknown);
    Tokens chained("#define A B\n#define B name\nint A;\n");
    require(chained.location("name").extent == sema::EditorExtent::Unknown);
    Tokens spliced("int lo\\\ncal;\n");
    require(spliced.location("local").extent == sema::EditorExtent::Unknown);
    Tokens ucn("int caf\\u00e9;\n");
    require(ucn.location("caf\xC3\xA9").extent == sema::EditorExtent::Unknown);
    Tokens remapped("int before;\n#line 71 \"original.cpp\"\nint after;\n#line 4 \"identifier.cpp\"\nint reset;\n");
    require(remapped.location("before").extent == sema::EditorExtent::ByteRange);
    auto after = remapped.location("after");
    require(after.extent == sema::EditorExtent::Unknown && after.file == "original.cpp" && after.line == 71);
    require(remapped.location("reset").extent == sema::EditorExtent::Unknown);
    auto configuration = options(); configuration.builtin_declarations = "int synthesized;\n";
    Tokens builtin("int real;\n", configuration);
    require(builtin.location("synthesized").extent == sema::EditorExtent::Unknown);
    require(builtin.location("real").extent == sema::EditorExtent::ByteRange);
}
struct BindingLocations : sema::EditorWalkVisitor {
    std::vector<std::pair<std::string, uint32_t>> names;
    void named_binding(const sema::Binding&, const Identifier& name, uint32_t location) override {
        names.emplace_back(std::string(name.spelling, name.length), location);
    }
};
void parser_names_feed_normal_editor_report() {
    const std::string source = "int item;\nusing Number = int;\nint use(){ return item; }\n";
    auto configuration = options();
    std::istringstream input(source);
    Preprocessor processor(configuration, "identifier.cpp", &input);
    PostTokenizer post(processor, &processor.identifiers(), configuration.literals, configuration.target, false, 23);
    post.defer_imaginary_values(); post.set_source_positions(processor, false, false);
    Arena spellings, arena;
    syntax::ParseTokenStream stream(post, spellings, false);
    syntax::Parser parser(stream, processor.identifiers(), arena, false, true, true, false, false, true, false);
    parser.set_source_positions(processor);
    auto* unit = parser.parse_translation_unit(); require(unit && unit->declarations.size == 3);
    sema::Binding item{}, alias{}, function{};
    static_cast<syntax::SimpleDecl*>(unit->declarations[0])->declarators[0].declared = &item;
    static_cast<syntax::AliasDecl*>(unit->declarations[1])->declared = &alias;
    static_cast<syntax::FunctionDecl*>(unit->declarations[2])->declared = &function;
    BindingLocations locations; sema::WalkEditorFacts(*unit, locations);
    require(locations.names.size() == 3);
    for (const auto& named : locations.names) {
        auto at = sema::editor_identifier_location(processor, named.second, named.first);
        require(at.extent == sema::EditorExtent::ByteRange);
        require(at.source.beginByte == source.find(named.first));
    }
    std::ostringstream out;
    sema::PrintEditorFacts(*unit, processor, "identifier-unit", out);
    const std::string json = out.str();
    require(json.find("\"extent\":\"byte-range\",\"range\":{\"file\":\"identifier.cpp\",\"beginByte\":4,\"endByte\":8}") != std::string::npos);
    const auto use = source.rfind("item");
    require(json.find("\"beginByte\":" + std::to_string(use) + ",\"endByte\":" + std::to_string(use + 4)) != std::string::npos);
}
}
int main() {
    physical_bytes_and_owned_source();
    expansions_and_translations_keep_points();
    parser_names_feed_normal_editor_report();
}
