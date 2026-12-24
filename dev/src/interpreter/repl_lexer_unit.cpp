// SPDX-License-Identifier: Apache-2.0
#include "test_support.hpp"
namespace cxc::interpret {
TEST(InterpreterReplLexer, CommentsDoNotChangeTokenByteOffsets) {
    auto result = lex_repl("/* gap */ int x = 42;");
    ASSERT_TRUE(result) << result.error.message;
    ASSERT_GE(result->size(), 6u);
    EXPECT_EQ(result->front().text, "int");
    EXPECT_EQ(result->front().offset, 10u);
    EXPECT_EQ(result->at(1).kind, TokenKind::identifier);
    EXPECT_EQ(result->at(3).kind, TokenKind::number);
    EXPECT_EQ(result->back().kind, TokenKind::end);
}
TEST(InterpreterReplLexer, GroupedDigitsFormSingleNumericTokens) {
    const std::string source = "0b10'10 + 0x2a'00 + 1.2'5e1";
    auto tokens = lex_repl(source);
    ASSERT_TRUE(tokens) << tokens.error.message;
    EXPECT_EQ(tokens->at(0).text, "0b10'10");
    EXPECT_EQ(tokens->at(2).text, "0x2a'00");
    EXPECT_EQ(tokens->at(4).text, "1.2'5e1");
    EXPECT_EQ(tokens->at(4).offset, source.find("1.2"));
    for (const char* invalid : {"12''34", "0b10'2", "1e'2", "0x'2a", "1'"}) {
        auto rejected = lex_repl(invalid);
        EXPECT_FALSE(rejected) << invalid;
        EXPECT_EQ(rejected.error.code, ErrorCode::syntax) << invalid;
    }
}

TEST(InterpreterReplLexer, IncompleteCommentsAndStringsHaveSyntaxErrors) {
    auto comment = lex_repl("int x = 1; /*");
    EXPECT_FALSE(comment);
    EXPECT_EQ(comment.error.code, ErrorCode::syntax);
    auto string = lex_repl("\"unfinished");
    EXPECT_FALSE(string);
    EXPECT_EQ(string.error.code, ErrorCode::syntax);
    // No source file/line/column is invented from the human-readable byte text.
    EXPECT_FALSE(string.error.location.present());
}
TEST(InterpreterReplLexer, QuotedTextAndQualifiedStringKeepOwnedTokensAndOffsets) {
    std::string source="std::string text = \"a\\0b\"; text[1];";
    auto tokens=lex_repl(source);
    ASSERT_TRUE(tokens) << tokens.error.message;
    EXPECT_EQ(tokens->at(1).text,"::");
    EXPECT_EQ(tokens->at(5).kind,TokenKind::string_literal);
    EXPECT_EQ(tokens->at(5).offset,19u);
    source.assign(source.size(),'x');
    EXPECT_EQ(tokens->at(5).text,"\"a\\0b\"");
    EXPECT_EQ(tokens->at(8).text,"[");
    EXPECT_EQ(tokens->at(10).text,"]");
    EXPECT_FALSE(lex_repl("L\"wide\""));
    auto narrow = lex_repl("'c'");
    ASSERT_TRUE(narrow);
    EXPECT_EQ(narrow->front().kind, TokenKind::character_literal);
    EXPECT_FALSE(lex_repl("L'c'"));
}

TEST(InterpreterReplLexer, RawStringsPreserveSpellingAndOffsets) {
    for (const char* literal : {"R\"()\"", "R\"tag(contents)tag\"", "R\"abcdefghijklmnop(x)abcdefghijklmnop\""}) {
        const std::string source = std::string("/* gap */ ") + literal + ";";
        auto tokens = lex_repl(source);
        ASSERT_TRUE(tokens) << tokens.error.message;
        ASSERT_EQ(tokens->size(), 3u);
        EXPECT_EQ(tokens->at(0).kind, TokenKind::string_literal);
        EXPECT_EQ(tokens->at(0).text, literal);
        EXPECT_EQ(tokens->at(0).offset, 10u);
        EXPECT_EQ(tokens->at(1).text, ";");
        EXPECT_EQ(tokens->at(1).offset, source.size() - 1);
        EXPECT_EQ(tokens->back().offset, source.size());
    }
}

TEST(InterpreterReplLexer, RawStringsIgnoreFalseClosersAndPreserveNewlines) {
    const std::string literal = "R\"tag(\"quoted\" \\path\n// text /* */ )ta\" )tagX\" )tag\\\"\r\nend)tag\"";
    const std::string source = "x + " + literal + " + 7";
    auto tokens = lex_repl(source);
    ASSERT_TRUE(tokens) << tokens.error.message;
    ASSERT_EQ(tokens->size(), 6u);
    EXPECT_EQ(tokens->at(2).kind, TokenKind::string_literal);
    EXPECT_EQ(tokens->at(2).text, literal);
    EXPECT_EQ(tokens->at(2).offset, 4u);
    EXPECT_EQ(tokens->at(3).offset, source.find(" + 7") + 1);
    EXPECT_EQ(tokens->at(4).offset, source.size() - 1);
}

TEST(InterpreterReplLexer, InvalidRawDelimitersAndIncompleteLiteralsAreSyntaxErrors) {
    for (const char* invalid : {
             "R\"bad tag(x)bad tag\"", "R\"bad\t(x)bad\"", "R\"bad\n(x)bad\"",
             "R\"bad\\(x)bad\\\"", "R\"bad)(x)bad)\"",
             "R\"abcdefghijklmnopq(x)abcdefghijklmnopq\"",
             "R\"", "R\"tag", "R\"tag(", "R\"(unfinished", "R\"tag(x)ta\"", "R\"tag(x)tag"}) {
        auto rejected = lex_repl(invalid);
        EXPECT_FALSE(rejected) << invalid;
        EXPECT_EQ(rejected.error.code, ErrorCode::syntax) << invalid;
    }
    auto offset = lex_repl("1 + R\"tag(x)ta\"");
    EXPECT_FALSE(offset);
    EXPECT_NE(offset.error.message.find("byte offset 4"), std::string::npos);
}

TEST(InterpreterReplLexer, UnsupportedStringPrefixesRemainErrors) {
    for (const char* invalid : {"L\"wide\"", "u\"wide\"", "U\"wide\"", "u8\"text\"",
                                "LR\"(wide)\"", "uR\"(wide)\"", "UR\"(wide)\"", "u8R\"(wide)\""}) {
        auto rejected = lex_repl(invalid);
        EXPECT_FALSE(rejected) << invalid;
        EXPECT_EQ(rejected.error.code, ErrorCode::syntax) << invalid;
    }
}
}
