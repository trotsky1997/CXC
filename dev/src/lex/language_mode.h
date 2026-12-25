#pragma once

#include <string>

#include "lex/number_literal.h"
#include "preprocess/lexer/pp_lexer.h"
#include "support/tool_errors.h"

// One mode description for the source driver and standalone token tools.
struct LanguageMode
{
	uint8_t edition;
	bool strict;
	NumberDialect literals;
	// Unqualified assignment tools consume the course-defined LF physical input.
	bool course_source = false;

	SourceTranslation source_translation() const
	{
		SourceTranslation translation;
		translation.c_line_endings = !course_source;
		translation.trigraphs = edition < 17;
		translation.spaced_splices = edition >= 23;
		return translation;
	}

	PPLexerOptions lexer_options() const
	{
		PPLexerOptions options;
		options.digit_separators = HasNumberSyntax(literals, number_syntax::Separators);
		options.binary_exponents = HasNumberSyntax(literals, number_syntax::HexFloat);
		options.cxx_edition = edition;
		options.crlf_splices = !course_source;
		return options;
	}
};

inline LanguageMode ReadLanguageMode(const std::string& standard)
{
	static const struct
	{
		const char* names[4];
		uint8_t edition;
		NumberDialect literals;
	} modes[] = { { { "c++11", "gnu++11", "c++0x", "gnu++0x" }, 11, NumberDialect::Cxx11 },
		{ { "c++14", "gnu++14", "c++1y", "gnu++1y" }, 14, NumberDialect::Cxx14 },
		{ { "c++17", "gnu++17", "c++1z", "gnu++1z" }, 17, NumberDialect::Cxx17 },
		{ { "c++20", "gnu++20", "c++2a", "gnu++2a" }, 20, NumberDialect::Cxx17 },
		{ { "c++23", "gnu++23", "c++2b", "gnu++2b" }, 23, NumberDialect::Cxx23 },
		{ { "c++26", "gnu++26", "c++2c", "gnu++2c" }, 26, NumberDialect::Cxx23 },
		{ { "c++29", "gnu++29", "c++2d", "gnu++2d" }, 29, NumberDialect::Cxx29 } };
	for (const auto& mode : modes)
		for (const char* name : mode.names)
			if (standard == name)
				return LanguageMode{ mode.edition, standard.compare(0, 3, "gnu") != 0, mode.literals };
	throw InvocationError("unsupported language standard: " + standard);
}

inline LanguageMode ReadTokenToolMode(int argc, char** argv)
{
	LanguageMode mode = ReadLanguageMode("c++11");
	mode.course_source = argc == 1;
	for (int i = 1; i < argc; ++i)
	{
		const std::string argument(argv[i]);
		if (argument.compare(0, 5, "-std=") != 0)
			throw InvocationError("invalid usage");
		mode = ReadLanguageMode(argument.substr(5));
	}
	return mode;
}
