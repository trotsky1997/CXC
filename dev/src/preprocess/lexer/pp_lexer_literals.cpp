#include "preprocess/lexer/pp_lexer.h"

#include "preprocess/lexer/char_classes.h"

#include <algorithm>

namespace {

// [lex.ccon] 2.14.3 simple-escape-sequence characters after the backslash.
bool IsSimpleEscapeChar(int32_t c)
{
	switch (c)
	{
	case '\'':
	case '"':
	case '?':
	case '\\':
	case 'a':
	case 'b':
	case 'f':
	case 'n':
	case 'r':
	case 't':
	case 'v':
		return true;
	default:
		return false;
	}
}

// [lex.string] 2.14.5p2: a raw string delimiter has at most 16 characters.
const unsigned kMaxRawStringDelimiterChars = 16;

// The part of a raw string literal after its opening quote.
struct RawStringExtent
{
	// Offset just past the closing quote.
	uint32_t end;
	// Whether the physical bytes are the UTF-8 spelling of the characters,
	// that is, no Windows-1252 byte was mapped.
	bool verbatim;
};

// A raw-view character that phase 1 mapped from one Windows-1252 byte.
bool IsMappedByte(const SourceChar& c)
{
	return c.code_point >= 0x80 && c.end - c.begin == 1;
}

// Scans `d-char-sequence ( r-char-sequence ) d-char-sequence "` in the raw
// view from `begin`. The closing delimiter matches by character.
RawStringExtent ScanRawString(const TranslationReader& reader, uint32_t token_begin, uint32_t begin)
{
	int32_t delimiter[kMaxRawStringDelimiterChars];
	unsigned delimiter_chars = 0;
	bool verbatim = true;
	SourceChar c = reader.raw(begin);
	while (c.code_point != '(')
	{
		if (c.code_point == kEndOfSource)
			throw SourceError(token_begin, "unterminated raw string literal");
		if (!IsRawStringDelimiterChar(c.code_point))
			throw SourceError(c.begin, "invalid raw string delimiter");
		if (delimiter_chars == kMaxRawStringDelimiterChars)
			throw SourceError(c.begin, "raw string delimiter is too long");
		delimiter[delimiter_chars++] = c.code_point;
		verbatim = verbatim && !IsMappedByte(c);
		c = reader.raw(c.end);
	}

	for (;;)
	{
		c = reader.raw(c.end);
		if (c.code_point == kEndOfSource)
			throw SourceError(token_begin, "unterminated raw string literal");
		verbatim = verbatim && !IsMappedByte(c);
		if (c.code_point != ')')
			continue;
		// A mismatched character is still r-char and is rescanned above.
		SourceChar close = c;
		unsigned matched = 0;
		for (; matched <= delimiter_chars; ++matched)
		{
			close = reader.raw(close.end);
			if (close.code_point != (matched < delimiter_chars ? delimiter[matched] : '"'))
				break;
			verbatim = verbatim && !IsMappedByte(close);
		}
		if (matched > delimiter_chars)
			return RawStringExtent{ close.end, verbatim };
	}
}

} // namespace

const PPToken& PPLexer::lex_quoted_literal(PPTokenKind plain, PPTokenKind user_defined)
{
	// cur_ is the opening quote; any encoding prefix is already taken.
	// The c-char/s-char sequence may be empty: `''` lexes as a
	// character-literal and later phases reject it as a literal.
	const SourceChar opening = cur_;
	const int32_t quote = opening.code_point;
	// A complete plain ASCII literal can be copied without reprocessing
	// escapes or changing its source coordinates. All complex spellings
	// still take the normal translation-reader path below.
	const auto& hints = lexical_hints_.simple_quoted;
	const auto found = std::lower_bound(hints.begin(), hints.end(), opening.begin,
		[](const cxc::gpu_compile::PhysicalLexRun& run, uint32_t offset) { return run.first < offset; });
	if (opening.end == opening.begin + 1 && found != hints.end() &&
		found->first == opening.begin && found->second > opening.end && found->second <= source_.size()) {
		append_source_bytes(opening.begin, found->second);
		cur_ = reader_.logical(found->second);
		return finish_literal(plain, user_defined);
	}
	take(cur_);
	for (;;)
	{
		const int32_t c = cur_.code_point;
		if (c == quote)
		{
			take(cur_);
			return finish_literal(plain, user_defined);
		}
		if (c == '\n' || c == kEndOfSource)
		{
			// A lone quote is its own preprocessing token, with undefined
			// behavior (2.5p2); hosted sources have one in skipped text and
			// the words of a directive, as in `don't`.
			if (!lone_quotes_ || opening.begin != token_begin_)
				throw SourceError(token_begin_, "unterminated quoted literal");
			cur_ = opening;
			start_token();
			take(cur_);
			return finish(PPTokenKind::NonWhitespaceCharacter);
		}
		if (c == '\\')
			lex_escape_sequence(c_source_ && plain == PPTokenKind::StringLiteral);
		else
			take(cur_);
	}
}

void PPLexer::lex_escape_sequence(bool c_string)
{
	// Preserve C string literal spellings so a macro can name a header
	// containing literal backslashes. Conversion later validates the escapes
	// when the token is used as a string.
	const SourceChar backslash = cur_;
	const SourceChar introducer = peek_after(backslash);
	const int32_t c = introducer.code_point;
	if (IsSimpleEscapeChar(c) || (gnu_escapes_ && (c == 'e' || c == 'E')))
	{
		take(backslash);
		take(introducer);
		return;
	}
	if (c_string && c != kEndOfSource && c != '\n')
	{
		UniversalCharacterName ucn;
		if ((c == 'u' || c == 'U') && read_universal_character_name(backslash, ucn))
		{
			const int32_t value = static_cast<int32_t>(ucn.value);
			if (IsControlCharacter(value) || IsBasicSourceCharacter(value))
				token_.spelling_flags |= kC23LiteralUcn;
			if (ucn.end - backslash.begin == ucn.length)
			{
				append_source_bytes(backslash.begin, ucn.end);
				cur_ = reader_.logical(ucn.end);
				return;
			}
		}
		take(backslash);
		take(introducer);
		return;
	}
	if (IsOctalDigit(c))
	{
		take(backslash);
		for (int digits = 0; digits < 3 && IsOctalDigit(cur_.code_point); ++digits)
			take(cur_);
		return;
	}
	if (cxx23_ && (c == 'x' || c == 'o') && peek_after(introducer).code_point == '{')
	{
		take(backslash);
		take(introducer);
		take(cur_);
		const uint32_t first = cur_.begin;
		while (c == 'x' ? IsHexDigit(cur_.code_point) : IsOctalDigit(cur_.code_point))
			take(cur_);
		if (cur_.begin == first || cur_.code_point != '}')
			throw SourceError(backslash.begin, "invalid delimited numeric escape");
		take(cur_);
		return;
	}
	if (c == 'x')
	{
		take(backslash);
		take(introducer);
		if (!IsHexDigit(cur_.code_point))
			throw SourceError(backslash.begin, "hex escape has no digits");
		while (IsHexDigit(cur_.code_point))
			take(cur_);
		return;
	}
	if (c == 'u' || c == 'U' || (cxx23_ && c == 'N'))
	{
		lex_literal_universal_character_name(backslash);
		return;
	}
	if (conditional_escapes_ && c != kEndOfSource && c != '\n')
	{
		take(backslash);
		take(introducer);
		return;
	}
	throw SourceError(backslash.begin, "invalid escape sequence");
}

void PPLexer::lex_literal_universal_character_name(const SourceChar& backslash)
{
	UniversalCharacterName ucn;
	if (!read_universal_character_name(backslash, ucn))
		throw SourceError(backslash.begin, "invalid escape sequence");
	if (!IsUniversalCharacterValue(ucn.value))
		throw SourceError(backslash.begin, "invalid universal character value");

	const int32_t value = static_cast<int32_t>(ucn.value);
	if (IsControlCharacter(value) || IsBasicSourceCharacter(value))
	{
		// Keep the escape spelled for phase 5 so a decoded quote cannot
		// change the token's structure. In C the edition check also
		// belongs to conversion, after macro replacement.
		if (c_source_)
			token_.spelling_flags |= kC23LiteralUcn;
		take(backslash);
		while (cur_.begin < ucn.end)
			take(cur_);
		return;
	}
	take_ucn(ucn, SourceChar{ value, ucn.begin, ucn.end });
}

const PPToken& PPLexer::finish_literal(PPTokenKind plain, PPTokenKind user_defined)
{
	// Only C++ treats an adjacent identifier as a user-defined suffix.
	return finish(!c_source_ && take_identifier_suffix() ? user_defined : plain);
}

const PPToken& PPLexer::lex_raw_string_literal()
{
	// The prefix and opening quote were read through phases 1 and 2. From
	// here to the closing quote trigraphs and splices are reverted, so the
	// rest of the literal is read from the raw view.
	append(cur_);
	const uint32_t begin = cur_.end;
	const RawStringExtent extent = ScanRawString(reader_, token_begin_, begin);
	if (extent.verbatim)
	{
		append_source_bytes(begin, extent.end);
	}
	else
	{
		for (uint32_t offset = begin; offset < extent.end;)
		{
			const SourceChar c = reader_.raw(offset);
			append(c);
			offset = c.end;
		}
	}
	cur_ = reader_.logical(extent.end);
	return finish_literal(PPTokenKind::StringLiteral, PPTokenKind::UserDefinedStringLiteral);
}

bool PPLexer::try_lex_header_name()
{
	// `<` h-char-sequence `>` or `"` q-char-sequence `"` on one line. If no
	// header-name can be formed, the characters lex as ordinary tokens.
	const int32_t close = cur_.code_point == '<' ? '>' : '"';
	SourceChar c = peek_after(cur_);
	if (c.code_point == close)
		return false;
	while (c.code_point != close)
	{
		if (c.code_point == '\n' || c.code_point == kEndOfSource)
			return false;
		c = peek_after(c);
	}

	// C header names use the written backslash. The course profile also
	// recognizes universal-character names in header tokens.
	const uint32_t end = c.end;
	while (cur_.begin < end)
	{
		UniversalCharacterName ucn;
		if (cur_.code_point == '\\' && !c_source_ && read_universal_character_name(cur_, ucn))
			take(ucn_outside_literal(ucn));
		else
			take(cur_);
	}
	return true;
}
