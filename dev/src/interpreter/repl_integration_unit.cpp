// SPDX-License-Identifier: Apache-2.0
#include "repl.hpp"
#include "repl_script.hpp"
#include "test_support.hpp"

namespace cxc { namespace interpret {

// Source-only integration entry point for the local test runner.
bool repl_integration_unit() {
    ReplScriptSegmenter segmenter;
    Session session;
    std::size_t count = 0;
    auto execute = [&](const std::vector<ScriptStatement>& statements) {
        for (const auto& statement : statements) {
            if (statement.line_begin == 0 || statement.line_end < statement.line_begin) return false;
            auto reply = session.submit(statement.source);
            if (!reply) return false;
            ++count;
        }
        return true;
    };
    auto first = segmenter.feed("int n = 2; std::string s = \"ab\";\n"
                                "s = s + \"c");
    if (!first || !execute(first->statements) || !first->needs_more_input) return false;
    auto second = segmenter.feed("\"; n = 7; auto t = s + \"!\";\n"
                                 "int length = t.size(); int byte = t[1];\n");
    if (!second || !execute(second->statements)) return false;
    auto finish = segmenter.finish();
    if (!finish || finish->incomplete || !execute(finish->statements) || count != 7) return false;
    auto text = session.submit("t;");
    if (!text || !text->has_value || !text->text || text->text->bytes() != "abc!") return false;
    auto length = session.submit("length;");
    auto byte = session.submit("byte;");
    auto number = session.submit("n;");
    if (!length || !byte || !number || length->text || byte->text || number->text ||
        !length->has_value || !byte->has_value || !number->has_value ||
        signed_value(length->value) != 4 || signed_value(byte->value) != 'b' ||
        signed_value(number->value) != 7) return false;
    auto size = session.submit("s.size();");
    if (!size || !size->has_value || signed_value(size->value) != 3) return false;
    if (session.submit("s[99];")) return false;
    if (session.history().size() == 0) return false;
    session.reset();
    if (!session.variables().empty() || !session.texts().empty() || session.history().size() != 0) return false;
    if (session.submit("s;")) return false;
    segmenter.reset();
    auto incomplete = segmenter.feed("int unfinished = (1 +\n");
    if (!incomplete || !incomplete->needs_more_input) return false;
    auto diagnostic = segmenter.finish();
    return diagnostic && diagnostic->incomplete && diagnostic->incomplete->line >= 1;
}

TEST(InterpreterReplIntegration, ScriptSegmentsUseTheOwningTextSession) {
    EXPECT_TRUE(repl_integration_unit());
}

} } // namespace cxc::interpret
