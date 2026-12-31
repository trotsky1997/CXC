#pragma once

#include <cstdint>
#include <string>

#include "lex/source_language.h"
#include "gpu_compile/stages.hpp"
#include "gpu_compile/native_lexical_hints.hpp"
#include "lex/token_spelling.h"
#include "preprocess/lexer/pp_token.h"
#include "preprocess/source/source_buffer.h"
#include "preprocess/source/translation_reader.h"
#include "preprocess/tokens/pp_token_cursor.h"
#include "support/unicode/utf8.h"

namespace unicode {
class NfcCheck;
}

struct PPLexerOptions
{
	cxc::gpu_compile::Device compile_device = cxc::gpu_compile::Device::cpu;
	bool c_source = false;
	bool assembler = false;
	// ISO C before C11 recognizes only the wide L prefix.
	bool unicode_literal_prefixes = true;
	CEdition c_edition = CEdition::C17;
	bool line_comments = true;
	bool digraphs = true;
	// Added to token offsets: the buffer's base in a translation unit's
	// location space. SourceError offsets stay buffer offsets.
	uint32_t location_base = 0;
	// Header-names are lexed only after request_header_name(), when the
	// directive layer knows one may follow. Otherwise the lexer tracks
	// `#include` and `#include_next` at the start of a line itself.
	bool header_names_on_request = false;
	// The buffer holds token spellings that are past phases 1-2, so no
	// trigraph is replaced and no splice deleted (token pasting re-lexes
	// spellings, [cpp.concat] 16.3.3p3).
	bool token_text = false;
	// A pp-number continues with `p` or `P` and a sign, as in C++17 (hosted
	// hexadecimal floating literals such as `0x1p+4`).
	bool binary_exponents = false;
	// C++14 pp-numbers may include apostrophes before digits or nondigits.
	bool digit_separators = false;
	// C++17 UTF-8 character literals and C++20 three-way comparison tokens.
	uint8_t cxx_edition = 11;
	// Hosted source comments may contain legacy bytes, never token spellings.
	bool legacy_comment_bytes = false;
	// A quote with no partner on its line is a token of its own (hosted).
	bool lone_quotes = false;
	// GNU source accepts escape-character spellings \e and \E.
	bool gnu_escapes = false;
	// Hosted GNU source may define and undefine new/delete macros.
	bool keyword_macros = false;
	// GNU C conditional escapes keep the character after the backslash.
	bool conditional_escapes = false;
	// Hosted GNU headers may use dollar signs in identifiers and macros.
	bool dollar_identifiers = false;
	// C and hosted sources may end lines in CRLF: a splice deletes the CR too.
	bool crlf_splices = false;
	std::vector<uint32_t>* spaced_splice_offsets = nullptr;
};

// Streaming preprocessing tokenizer: translation phase 3 over the phase 1-2
// view of one source buffer. Tokens are produced on demand; the lexer keeps
// only the current position, the header-name context and one scratch
// spelling buffer.
class PPLexer final : public PPTokenCursor
{
public:
	explicit PPLexer(const SourceBuffer& source, const PPLexerOptions& options = PPLexerOptions());

	// Lexes the next token. Once EndOfFile is returned, every later call
	// returns EndOfFile again. Throws SourceError for ill-formed input.
	const PPToken& next() override;
	const PPToken& next_retaining_comments();

	// The next token that is not white space may be a header-name
	// (header_names_on_request mode).
	void request_header_name() { context_ = DirectiveContext::AfterInclude; }
	void allow_line_comments() { line_comments_ = true; }
	cxc::gpu_compile::Device execution_device_used() const { return execution_device_used_; }
	std::size_t classified_byte_count() const { return byte_classes_.size(); }
	std::size_t identifier_hint_count() const { return lexical_hints_.identifiers.size(); }
	std::size_t comment_hint_count() const { return lexical_hints_.comments.size(); }
	std::size_t simple_quoted_hint_count() const { return lexical_hints_.simple_quoted.size(); }

	struct MacroSpellingScratch
	{
		std::string text;
		std::size_t normalized_prefix = 0;
	};
	void capture_macro_spelling(MacroSpellingScratch* scratch) { macro_spelling_ = scratch; }
	// Called for a token carrying kWrittenMacroSpelling before advancing.
	TokenSpelling written_macro_spelling();

	// Passes over the white-space sequences and new-lines before the next
	// other token, as next() would return them one by one. Returns the
	// PPTokenFlag bits they give that token: kLeadingSpace for any of them,
	// kStartOfLine too for a new-line.
	uint8_t skip_space();

	// For a reader that discards tokens. From the start of a line, passes
	// over the lines that begin with neither `#` nor `%` and hold only bytes
	// whose tokens end on the line and cannot be ill-formed, new-lines
	// included.
	void skip_plain_lines();
	// Passes over the rest of such a line up to its new-line; whether it did.
	bool skip_plain_line_rest();

private:
	// Where header-name tokens may appear: after `#include` or
	// `#include_next` at the start of a line ([lex.header] 2.9,
	// [cpp.include] 16.2), or on request. Whitespace does not change the
	// context.
	enum class DirectiveContext : uint8_t
	{
		LineStart,
		AfterHash,
		AfterInclude,
		Other
	};

	// A syntactically complete universal-character-name (value unchecked).
	struct UniversalCharacterName
	{
		uint32_t value;
		uint32_t begin;
		uint32_t end;
		uint32_t length; // logical bytes, excluding any physical line splices
	};

	// Token assembly (pp_lexer.cpp).
	void start_token();
	void make_dirty();
	void append(const SourceChar& c)
	{
		// A character whose bytes are contiguous with the clean prefix and
		// are exactly its UTF-8 encoding leaves the spelling a view of the
		// source. A deleted splice breaks contiguity. Trigraphs and
		// universal-character-names shrink and Windows-1252 bytes grow when
		// translated, so a length match rules them out.
		if (!dirty_ && c.begin == clean_end_ && c.end - c.begin == Utf8EncodedLength(c.code_point))
			clean_end_ = c.end;
		else
			append_translated(c);
		token_end_ = c.end;
	}
	[[gnu::cold]] void append_translated(const SourceChar& c);
	void append_source_bytes(uint32_t begin, uint32_t end);
	void take(const SourceChar& c)
	{
		append(c);
		cur_ = reader_.logical(c.end);
	}
	void skip(const SourceChar& c)
	{
		token_end_ = c.end;
		cur_ = reader_.logical(c.end);
	}
	void skip_comment(const SourceChar& c)
	{
		token_end_ = c.end;
		cur_ = reader_.logical(c.end, legacy_comment_bytes_);
	}
	SourceChar peek_after(const SourceChar& c) const { return reader_.logical(c.end); }
	// Source bytes: a run of bytes that are each their own character is
	// passed over as bytes, with the same result as taking or skipping its
	// characters one by one.
	const unsigned char* bytes() const { return reinterpret_cast<const unsigned char*>(source_.data()); }
	bool take_identifier_bytes();
	uint32_t plain_line_end(uint32_t at) const;
	void take_digit_bytes();
	void skip_comment_bytes(bool block);
	bool spelling_is(const char* text) const;
	const PPToken& finish(PPTokenKind kind, uint8_t punctuator = kNoPunctuator);
	const PPToken& finish_empty(PPTokenKind kind);
	void update_directive_context(PPTokenKind kind);

	// Whitespace, identifiers and numbers (pp_lexer.cpp).
	template<bool KeepComments>
	const PPToken& next_token();
	template<bool KeepComments>
	bool skip_whitespace_sequence();
	void skip_block_comment();
	bool read_universal_character_name(const SourceChar& backslash, UniversalCharacterName& ucn) const;
	SourceChar ucn_outside_literal(const UniversalCharacterName& ucn) const;
	void take_ucn(const UniversalCharacterName& ucn, const SourceChar& decoded);
	bool take_identifier_suffix();
	bool take_identifier_continue();
	bool is_identifier_continue(int32_t code_point) const;
	void take_unicode_identifier_tail(unicode::NfcCheck& check);
	const PPToken& lex_unicode_identifier(const SourceChar& first, const UniversalCharacterName* ucn);
	const PPToken& lex_identifier_or_prefixed_literal();
	const PPToken& lex_backslash();
	const PPToken& lex_pp_number();

	// Literals and header names (pp_lexer_literals.cpp).
	const PPToken& lex_quoted_literal(PPTokenKind plain, PPTokenKind user_defined);
	const PPToken& lex_raw_string_literal();
	const PPToken& finish_literal(PPTokenKind plain, PPTokenKind user_defined);
	void lex_escape_sequence(bool c_string);
	void lex_literal_universal_character_name(const SourceChar& backslash);
	bool try_lex_header_name();

	// Operators, punctuators and spelling classes (pp_lexer_punctuators.cpp).
	void current_spelling(const char*& spelling, uint32_t& length) const;
	uint8_t try_lex_punctuator();
	bool is_encoding_prefix() const;
	[[gnu::cold]] bool is_character_prefix() const;
	bool is_raw_string_prefix() const;
	uint8_t identifier_like_operator() const;

	const SourceBuffer& source_;
	std::vector<cxc::gpu_compile::ByteClass> byte_classes_;
	cxc::gpu_compile::NativeLexicalHints lexical_hints_;
	cxc::gpu_compile::Device execution_device_used_ = cxc::gpu_compile::Device::cpu;
	TranslationReader reader_;
	SourceChar cur_;
	PPToken token_;
	// While !dirty_, the spelling is source bytes [token_begin_, clean_end_);
	// the first translated character copies that prefix into scratch_.
	std::string scratch_;
	MacroSpellingScratch* macro_spelling_ = nullptr;
	uint32_t token_begin_;
	uint32_t clean_end_;
	uint32_t token_end_;
	uint32_t base_;
	bool dirty_;
	bool header_names_on_request_;
	bool c_source_;
	bool assembler_;
	bool unicode_literal_prefixes_;
	CEdition c_edition_;
	bool line_comments_;
	bool digraphs_;
	bool binary_exponents_;
	bool digit_separators_;
	bool utf8_character_literals_;
	bool cxx20_;
	bool cxx26_;
	bool unicode_identifiers_;
	bool cxx23_;
	bool legacy_comment_bytes_;
	bool lone_quotes_;
	bool gnu_escapes_;
	bool keyword_macros_;
	bool conditional_escapes_;
	bool dollar_identifiers_;
	DirectiveContext context_;
};
