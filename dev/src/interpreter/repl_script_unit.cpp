#include "repl_script.hpp"
#include "test_support.hpp"
#include <cassert>
#include <string>
#include <string_view>
#include <vector>

namespace cxc { namespace interpret { namespace {
TEST(InterpreterReplScript, DigitSeparatorsKeepStatementsAndByteRanges) {
    auto many = segment_repl_script("int count = 2;\n// retained\ncount + 3;");
    assert(many && many->size() == 2);
    assert((*many)[0].kind == ScriptStatementKind::declaration);
    assert((*many)[1].kind == ScriptStatementKind::expression);
    assert((*many)[1].source.find("// retained") != std::string::npos);
    assert((*many)[1].byte_begin == 14);

    auto function = segment_repl_script("int twice(int x) {\n  return x * 2;\n}\n");
    assert(function && function->size() == 1);
    assert((*function)[0].kind == ScriptStatementKind::function_definition);
    assert((*function)[0].line_begin == 1 && (*function)[0].line_end == 3);
    assert((*function)[0].source.find("return x * 2;") != std::string::npos);

    ReplScriptSegmenter incremental;
    auto first = incremental.feed("value + ");
    assert(first && first->statements.empty() && first->needs_more_input);
    auto second = incremental.feed("other\n");
    assert(second && second->statements.size() == 1);
    auto end = incremental.finish();
    assert(end && !end->incomplete);

    auto incomplete = segment_repl_script("(value + 1");
    assert(!incomplete && incomplete.error.code == ErrorCode::syntax);

    // Segmentation alone must preserve separators and quoted delimiters.
    const std::string script =
        "double grouped() {\n"
        "  char c = ';'; /* 1'000 } */\n"
        "  const char* s = \"0x2a'ff ; }\";\n"
        "  return 1'000 + 0b10'10 + 0x2a'ff + 1.2'5;\n"
        "}\n"
        "int next = 1'000;";
    auto grouped = segment_repl_script(script);
    assert(grouped && grouped->size() == 2);
    assert((*grouped)[0].kind == ScriptStatementKind::function_definition);
    assert((*grouped)[1].kind == ScriptStatementKind::declaration);
    assert((*grouped)[0].source.find("1.2'5;") != std::string::npos);
    assert((*grouped)[0].byte_end == (*grouped)[1].byte_begin);

    // Split at every byte, including inside prefixes, separators and quotes.
    ReplScriptSegmenter chunks;
    std::vector<ScriptStatement> statements;
    for (std::size_t i = 0; i < script.size(); ++i) {
        auto feed = chunks.feed(std::string_view(script).substr(i, 1));
        assert(feed);
        for (const auto& statement : feed->statements) statements.push_back(statement);
    }
    auto finished = chunks.finish();
    assert(finished && !finished->incomplete);
    for (const auto& statement : finished->statements) statements.push_back(statement);
    assert(statements.size() == grouped->size());
    for (std::size_t i = 0; i < statements.size(); ++i) {
        assert(statements[i].kind == (*grouped)[i].kind);
        assert(statements[i].source == (*grouped)[i].source);
        assert(statements[i].byte_begin == (*grouped)[i].byte_begin);
        assert(statements[i].byte_end == (*grouped)[i].byte_end);
    }
}
TEST(InterpreterReplScript, BracedScalarWithCallIsOneDeclaration) {
    const auto script = segment_repl_script(
        "int twice(int x) /* body */ { int v{x}; return v * 2; }\n"
        "int n{twice(3)}; int m = {(n + 1)}; m\n");
    assert(script && script->size() == 4);
    assert((*script)[0].kind == ScriptStatementKind::function_definition);
    assert((*script)[1].kind == ScriptStatementKind::declaration);
    assert((*script)[2].kind == ScriptStatementKind::declaration);
    assert((*script)[3].kind == ScriptStatementKind::expression);
}
TEST(InterpreterReplScript, RawLiteralsPreserveSourceAndRangesAcrossFeeds) {
    const std::string script =
        "const char* empty = R\"(a; \" // /* { [ )\n)b)\";"
        "\nconst char* named = R\"tag(first )ta\" ; } //\n"
        "second )tagX\" /* [ \\ ' )tag\";"
        "\nint f() {\n  const char* s = R\"x(}; ; /*\n\" )x\";\n  return 1'000;\n}"
        "\nint next = 2;";
    auto whole = segment_repl_script(script);
    assert(whole && whole->size() == 4);
    assert((*whole)[0].kind == ScriptStatementKind::declaration);
    assert((*whole)[1].kind == ScriptStatementKind::declaration);
    assert((*whole)[2].kind == ScriptStatementKind::function_definition);
    assert((*whole)[3].kind == ScriptStatementKind::declaration);
    std::size_t offset = 0;
    std::size_t line = 1;
    for (const auto& statement : *whole) {
        assert(statement.byte_begin == offset);
        assert(statement.source == script.substr(offset, statement.byte_end - offset));
        assert(statement.line_begin == line);
        for (std::size_t i = offset; i < statement.byte_end; ++i) {
            if (i + 1 == statement.byte_end) assert(statement.line_end == line);
            if (script[i] == '\n') ++line;
        }
        offset = statement.byte_end;
    }
    assert(offset == script.size());

    ReplScriptSegmenter incremental;
    std::vector<ScriptStatement> actual;
    for (std::size_t i = 0; i < script.size(); ++i) {
        auto feed = incremental.feed(std::string_view(script).substr(i, 1));
        assert(feed);
        for (const auto& statement : feed->statements) actual.push_back(statement);
    }
    auto finish = incremental.finish();
    assert(finish && !finish->incomplete);
    for (const auto& statement : finish->statements) actual.push_back(statement);
    assert(actual.size() == whole->size());
    for (std::size_t i = 0; i < actual.size(); ++i) {
        const auto& expected = (*whole)[i];
        assert(actual[i].kind == expected.kind);
        assert(actual[i].source == expected.source);
        assert(actual[i].byte_begin == expected.byte_begin);
        assert(actual[i].byte_end == expected.byte_end);
        assert(actual[i].line_begin == expected.line_begin);
        assert(actual[i].line_end == expected.line_end);
    }
}
TEST(InterpreterReplScript, RawLiteralIncompleteDiagnostics) {
    const std::string script = "int n = 1;\nconst char* s = R\"tag(hello;\n)ta\"";
    ReplScriptSegmenter incremental;
    auto feed = incremental.feed(script);
    assert(feed && feed->statements.size() == 1 && feed->needs_more_input);
    auto finish = incremental.finish();
    assert(finish && finish->incomplete);
    assert(finish->incomplete->kind == ScriptIncompleteKind::unterminated_string);
    assert(finish->incomplete->byte_offset == script.find("R\""));
    assert(finish->incomplete->line == 2);
    assert(!segment_repl_script(script));

    ReplScriptSegmenter prefix;
    auto partial = prefix.feed("R\"delimiter");
    assert(partial && partial->statements.empty() && partial->needs_more_input);
    auto incomplete = prefix.finish();
    assert(incomplete && incomplete->incomplete);
    assert(incomplete->incomplete->kind == ScriptIncompleteKind::unterminated_string);
    assert(incomplete->incomplete->byte_offset == 0);
}
} } } // namespace cxc::interpret
