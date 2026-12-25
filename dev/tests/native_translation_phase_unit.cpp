// SPDX-License-Identifier: Apache-2.0
#include "lex/language_mode.h"
#include "preprocess/source/translation_reader.h"
#include <cassert>
#include <string>

int main()
{
    char program[] = "pptoken";
    char* argv[] = { program, nullptr };
    const auto course = ReadTokenToolMode(1, argv);
    assert(course.course_source && !course.lexer_options().crlf_splices &&
           !course.source_translation().c_line_endings);
    assert(ReadLanguageMode("c++11").lexer_options().crlf_splices);
    auto modern = ReadLanguageMode("c++23").source_translation();
    auto old = ReadLanguageMode("c++14").source_translation();
    assert(modern.spaced_splices && !modern.trigraphs && old.trigraphs && !old.spaced_splices);
    SourceBuffer source("aa\\ \t\r\nbb\n", modern);
    TranslationReader reader(source, true, true);
    auto next = reader.logical(2);
    assert(next.code_point == 'b' && next.begin == 7 && next.end == 8);
    auto raw = reader.raw(2);
    assert(raw.code_point == '\\' && raw.begin == 2 && raw.end == 3);
    std::string tri = std::string("?") + "?=define\n";
    SourceBuffer old_source(tri, old), modern_source(tri, modern);
    auto old_char = TranslationReader(old_source).logical(0);
    auto new_char = TranslationReader(modern_source).logical(0);
    assert(old_char.code_point == '#' && old_char.end == 3 && new_char.code_point == '?' && new_char.end == 1);
    SourceBuffer valid("x\xCF\x80", modern);
    auto greek = TranslationReader(valid).logical(1);
    assert(greek.code_point == 0x03c0 && greek.begin == 1 && greek.end == 3);
    for (std::string bytes : {std::string("x\x80",2), std::string("x\xC0\xAF",3), std::string("x\xED\xA0\x80",4)})
    {
        SourceBuffer malformed(bytes, modern);
        for (bool translated : {false,true})
        {
            try
            {
                TranslationReader decoder(malformed, translated);
                (void)decoder.logical(1);
                assert(false);
            }
            catch (const SourceError& e)
            {
                assert(e.offset() == 1);
                assert(std::string(e.what()).find("UTF-8") != std::string::npos);
            }
        }
    }
}
