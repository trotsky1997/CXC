#include "preprocess/lexer/pp_lexer.h"

#include <algorithm>
#include <cstring>
#include <utility>

#include "preprocess/lexer/char_classes.h"
#include "support/unicode/identifier.h"
#include "support/unicode/utf8.h"

PPLexer::PPLexer(const SourceBuffer& source, const PPLexerOptions& options)
	: source_(source), reader_(source, !options.token_text, options.crlf_splices, options.spaced_splice_offsets),
	  cur_(reader_.logical(source.begin_offset())), token_(), token_begin_(0), clean_end_(0), token_end_(0),
	  base_(options.location_base), dirty_(false), header_names_on_request_(options.header_names_on_request),
	  c_source_(options.c_source), assembler_(options.assembler),
	  unicode_literal_prefixes_(options.unicode_literal_prefixes), c_edition_(options.c_edition),
	  line_comments_(options.line_comments), digraphs_(options.digraphs), binary_exponents_(options.binary_exponents),
	  digit_separators_(options.digit_separators), utf8_character_literals_(options.cxx_edition >= 17),
	  cxx20_(options.cxx_edition >= 20),
	  cxx26_(!options.c_source && !options.assembler && options.cxx_edition >= 26),
	  unicode_identifiers_(
		  !options.assembler && (options.c_source ? options.c_edition == CEdition::C23 : options.cxx_edition >= 23)),
	  cxx23_(!options.c_source && options.cxx_edition >= 23), legacy_comment_bytes_(options.legacy_comment_bytes),
	  lone_quotes_(options.lone_quotes), gnu_escapes_(options.gnu_escapes), keyword_macros_(options.keyword_macros),
	  conditional_escapes_(options.conditional_escapes), dollar_identifiers_(options.dollar_identifiers),
	  context_(options.header_names_on_request ? DirectiveContext::Other : DirectiveContext::LineStart)
{
	// Token pasting re-lexes spellings on the CPU. Physical source can use the
	// requested execution device without changing phase 1/2 source locations.
	if (options.compile_device != cxc::gpu_compile::Device::cpu && !options.token_text)
	{
		auto classified = cxc::gpu_compile::classify(source.physical_bytes(), options.compile_device);
		if (!classified)
			throw SourceError(source.begin_offset(), "compile device byte classification: " + classified.error);
		if (classified.value.size() != source.size())
			throw SourceError(source.begin_offset(), "compile device classifier returned an incomplete source image");
		execution_device_used_ = classified.used;
		byte_classes_ = std::move(classified.value);
		auto hints = cxc::gpu_compile::native_lexical_hints(source.physical_bytes(),byte_classes_,options.compile_device,line_comments_);
		if (!hints && options.compile_device == cxc::gpu_compile::Device::gpu)
			throw SourceError(source.begin_offset(), "compile device lexical hints: " + hints.error);
		if (hints) {
            if(hints.used==cxc::gpu_compile::Device::gpu)execution_device_used_=hints.used;
            lexical_hints_ = std::move(hints.value);
        }
	}
}

const PPToken& PPLexer::next()
{
	return next_token<false>();
}

const PPToken& PPLexer::next_retaining_comments()
{
	return next_token<true>();
}

template<bool KeepComments>
const PPToken& PPLexer::next_token()
{
	start_token();
	const int32_t c = cur_.code_point;
	if (c == kEndOfSource)
		return finish_empty(PPTokenKind::EndOfFile);
	if (c == '\n')
	{
		skip(cur_);
		return finish_empty(PPTokenKind::NewLine);
	}
	if ((IsHorizontalWhitespace(c) || c == '/') && skip_whitespace_sequence<KeepComments>())
	{
		if (KeepComments && clean_end_ != token_begin_)
			return finish(PPTokenKind::Comment);
		return finish_empty(PPTokenKind::WhitespaceSequence);
	}
	if (__builtin_expect(context_ == DirectiveContext::AfterInclude, 0) && (c == '<' || c == '"') &&
		try_lex_header_name())
		return finish(PPTokenKind::HeaderName);
	if (c >= 0x80)
	{
		if (unicode_identifiers_)
			return lex_unicode_identifier(cur_, nullptr);
		if (IsIdentifierStart(c, c_edition_ == CEdition::C99))
			return lex_identifier_or_prefixed_literal();
	}
	else if (IsAsciiNondigit(c) || (c == '$' && dollar_identifiers_))
		return lex_identifier_or_prefixed_literal();
	if (IsAsciiDigit(c) || (c == '.' && IsAsciiDigit(peek_after(cur_).code_point)))
		return lex_pp_number();
	if (c == '\'')
		return lex_quoted_literal(PPTokenKind::CharacterLiteral, PPTokenKind::UserDefinedCharacterLiteral);
	if (c == '"')
		return lex_quoted_literal(PPTokenKind::StringLiteral, PPTokenKind::UserDefinedStringLiteral);
	if (c == '\\')
		return lex_backslash();
	const uint8_t punctuator = try_lex_punctuator();
	if (__builtin_expect(punctuator != kNoPunctuator, 1))
		return finish(PPTokenKind::PreprocessingOpOrPunc, punctuator);

	// Any other single non-whitespace code point.
	take(cur_);
	return finish(PPTokenKind::NonWhitespaceCharacter);
}

// ---- token assembly -------------------------------------------------------

void PPLexer::start_token()
{
	token_begin_ = cur_.begin;
	clean_end_ = cur_.begin;
	token_end_ = cur_.begin;
	dirty_ = false;
	token_.spelling_flags = 0;
}

void PPLexer::make_dirty()
{
	if (dirty_)
		return;
	dirty_ = true;
	scratch_.assign(source_.data() + token_begin_, clean_end_ - token_begin_);
}

void PPLexer::append_translated(const SourceChar& c)
{
	make_dirty();
	AppendUtf8(scratch_, static_cast<char32_t>(c.code_point));
}

void PPLexer::append_source_bytes(uint32_t begin, uint32_t end)
{
	// [begin, end) is already the UTF-8 spelling of its characters.
	if (!dirty_ && begin == clean_end_)
	{
		clean_end_ = end;
	}
	else
	{
		make_dirty();
		scratch_.append(source_.data() + begin, end - begin);
	}
	token_end_ = end;
}

bool PPLexer::spelling_is(const char* text) const
{
	const std::size_t length = std::strlen(text);
	return token_.length == length && std::memcmp(token_.spelling, text, length) == 0;
}

const PPToken& PPLexer::finish(PPTokenKind kind, uint8_t punctuator)
{
	token_.kind = kind;
	token_.punctuator = punctuator;
	token_.begin = base_ + token_begin_;
	token_.end = base_ + token_end_;
	if (__builtin_expect(dirty_, 0))
	{
		token_.spelling = scratch_.data();
		token_.length = static_cast<uint32_t>(scratch_.size());
	}
	else
	{
		token_.spelling = source_.data() + token_begin_;
		token_.length = clean_end_ - token_begin_;
	}
	update_directive_context(kind);
	return token_;
}

const PPToken& PPLexer::finish_empty(PPTokenKind kind)
{
	token_.kind = kind;
	token_.punctuator = kNoPunctuator;
	token_.begin = base_ + token_begin_;
	token_.end = base_ + token_end_;
	token_.spelling = source_.data() + token_begin_;
	token_.length = 0;
	update_directive_context(kind);
	return token_;
}

void PPLexer::update_directive_context(PPTokenKind kind)
{
	// The compiler's preprocessor always lexes this way.
	if (__builtin_expect(header_names_on_request_, 1))
	{
		if (kind != PPTokenKind::WhitespaceSequence)
			context_ = DirectiveContext::Other;
		return;
	}
	switch (kind)
	{
	case PPTokenKind::WhitespaceSequence:
		return;
	case PPTokenKind::NewLine:
		context_ = DirectiveContext::LineStart;
		return;
	case PPTokenKind::PreprocessingOpOrPunc:
		context_ = context_ == DirectiveContext::LineStart && token_.punctuator == kHashPunctuator
			? DirectiveContext::AfterHash
			: DirectiveContext::Other;
		return;
	case PPTokenKind::Identifier:
		context_ = context_ == DirectiveContext::AfterHash && (spelling_is("include") || spelling_is("include_next"))
			? DirectiveContext::AfterInclude
			: DirectiveContext::Other;
		return;
	default:
		context_ = DirectiveContext::Other;
		return;
	}
}

// ---- whitespace and comments ------------------------------------------------

namespace {

// Classes of a source byte that is its own character wherever it stands:
// ASCII other than `\\` and `?`, which may begin a splice or a trigraph.
enum ByteClass : uint8_t
{
	// A letter, a digit or an underscore.
	kIdentifierByte = 1,
	// Horizontal white space.
	kSpaceByte = 2,
	// Inside a `//` comment: any such byte but a new-line.
	kLineCommentByte = 4,
	// Inside a block comment: any such byte but `*`.
	kBlockCommentByte = 8,
	// In a line whose tokens are discarded: any such byte but the new-line,
	// the quotes, `/` and the null byte that ends the image.
	kPlainLineByte = 16
};

// (o: such a byte of no other class; i: an identifier byte; w: white space;
// q: a quote, `/` or the null byte; n: the new-line; s: `*`; x: `\\`, `?` and
// the bytes that are not ASCII.)
const uint8_t q = kLineCommentByte | kBlockCommentByte, o = q | kPlainLineByte;
const uint8_t i = o | kIdentifierByte, w = o | kSpaceByte;
const uint8_t n = kBlockCommentByte, s = kLineCommentByte | kPlainLineByte, x = 0;

const uint8_t kByteClasses[256] = { q, o, o, o, o, o, o, o, o, w, n, w, w, w, o, o, //
	o, o, o, o, o, o, o, o, o, o, o, o, o, o, o, o,                                 //
	w, o, q, o, o, o, o, q, o, o, s, o, o, o, o, q,                                 //
	i, i, i, i, i, i, i, i, i, i, o, o, o, o, o, x,                                 //
	o, i, i, i, i, i, i, i, i, i, i, i, i, i, i, i,                                 //
	i, i, i, i, i, i, i, i, i, i, i, o, x, o, o, i,                                 //
	o, i, i, i, i, i, i, i, i, i, i, i, i, i, i, i,                                 //
	i, i, i, i, i, i, i, i, i, i, i, o, o, o, o, o,                                 //
	x };

const uint32_t kNoOffset = ~0u;
uint32_t lexical_decimal_hint_end(const std::vector<cxc::gpu_compile::PhysicalLexRun>& runs, uint32_t offset) {
    auto at=std::upper_bound(runs.begin(),runs.end(),offset,[](uint32_t key,const cxc::gpu_compile::PhysicalLexRun& run){return key<run.first;});
    if(at==runs.begin()) return kNoOffset;
    --at;
    return offset<at->second?at->second:kNoOffset;
}
uint32_t lexical_hint_end(const std::vector<cxc::gpu_compile::PhysicalLexRun>& runs, uint32_t begin) {
	auto at=std::lower_bound(runs.begin(),runs.end(),begin,[](const cxc::gpu_compile::PhysicalLexRun& run,uint32_t key){return run.first<key;});
	return at!=runs.end() && at->first==begin?at->second:kNoOffset;
}

} // namespace

template<bool KeepComments>
bool PPLexer::skip_whitespace_sequence()
{
	// A maximal run of non-new-line whitespace and comments.
	for (;;)
	{
		if (IsHorizontalWhitespace(cur_.code_point))
		{
			const unsigned char* const text = bytes();
			const uint32_t size = source_.size();
			uint32_t end = cur_.end;
            const auto hint=lexical_hint_end(lexical_hints_.horizontal_whitespace,cur_.begin);
            if(hint!=kNoOffset && cur_.end==cur_.begin+1 && hint>=end)end=hint;
			while (end < size && (byte_classes_.empty()
				? (kByteClasses[text[end]] & kSpaceByte) != 0
				: byte_classes_[end] == cxc::gpu_compile::ByteClass::space || text[end] == '\r'))
				++end;
			token_end_ = end;
			cur_ = reader_.logical(end);
			continue;
		}
		if (cur_.code_point != '/')
			return token_end_ != token_begin_;
		const SourceChar second = peek_after(cur_);
		const bool line_comment = second.code_point == '/' && line_comments_;
		if (!line_comment && second.code_point != '*')
			return token_end_ != token_begin_;
		if (KeepComments && token_end_ != token_begin_)
			return true;
        const auto hint=lexical_hint_end(lexical_hints_.comments,cur_.begin);
        if(hint!=kNoOffset && cur_.end==cur_.begin+1 && second.begin==cur_.end &&
            second.end==second.begin+1 && hint>=second.end) {
            token_end_=hint;
            cur_=reader_.logical(hint);
        }
        else if (line_comment)
        {
            skip_comment(second);
			while (cur_.code_point != '\n' && cur_.code_point != kEndOfSource)
				skip_comment_bytes(false);
		}
		else
		{
			skip_comment(second);
			skip_block_comment();
		}
		if (KeepComments)
		{
			clean_end_ = token_end_;
			return true;
		}
	}
}

// The new-line byte that ends the line from `at` where the line's tokens
// need no lexing to be discarded: they end on the line and none can be
// ill-formed. The line holds bytes that are their own characters, no quote
// and no block comment; a `//` comment runs to the new-line (in a hosted
// comment any byte may, short of a splice). kNoOffset for any other line.
uint32_t PPLexer::plain_line_end(uint32_t at) const
{
	const unsigned char* const text = bytes();
	for (;;)
	{
		while ((kByteClasses[text[at]] & kPlainLineByte) != 0)
			++at;
		if (text[at] == '\n')
			return at;
		if (text[at] != '/' || text[at + 1] == '*')
			return kNoOffset;
		if (text[at + 1] != '/' || !line_comments_)
		{
			++at;
			continue;
		}
		const unsigned char* const found = static_cast<const unsigned char*>(
			std::memchr(text + at, '\n', source_.size() - at));
		if (found == nullptr)
			return kNoOffset;
		const uint32_t last = static_cast<uint32_t>(found - text);
		if (legacy_comment_bytes_)
			return reader_.spliced_new_line(at + 2, last) ? kNoOffset : last;
		for (at += 2; at < last; ++at)
		{
			if (kByteClasses[text[at]] == 0)
				return kNoOffset;
		}
		return last;
	}
}

void PPLexer::skip_plain_lines()
{
	const unsigned char* const text = bytes();
	uint32_t at = cur_.begin;
	for (;;)
	{
		uint32_t first = at;
		while ((kByteClasses[text[first]] & kSpaceByte) != 0)
			++first;
		// (`#` or `%:` may begin a directive.)
		if (text[first] == '#' || text[first] == '%')
			break;
		const uint32_t end = plain_line_end(first);
		if (end == kNoOffset)
			break;
		at = end + 1;
	}
	if (at == cur_.begin)
		return;
	cur_ = reader_.logical(at);
	update_directive_context(PPTokenKind::NewLine);
}

bool PPLexer::skip_plain_line_rest()
{
	const uint32_t end = plain_line_end(cur_.begin);
	if (end == kNoOffset)
		return false;
	cur_ = reader_.logical(end);
	return true;
}

uint8_t PPLexer::skip_space()
{
	uint8_t flags = 0;
	for (;;)
	{
		const int32_t c = cur_.code_point;
		if (c == '\n')
		{
			cur_ = reader_.logical(cur_.end);
			flags |= kLeadingSpace | kStartOfLine;
			continue;
		}
		if (!IsHorizontalWhitespace(c) && c != '/')
			break;
		start_token();
		if (!skip_whitespace_sequence<false>())
			break;
		flags |= kLeadingSpace;
	}
	if ((flags & kStartOfLine) != 0)
		update_directive_context(PPTokenKind::NewLine);
	return flags;
}

// Skips the comment character cur_ and the bytes after it that are their own
// characters and do not end the comment (a new-line ends a `//` comment, and
// a block comment's `*` is looked at by its caller).
void PPLexer::skip_comment_bytes(bool block)
{
	const unsigned char* const text = bytes();
	const uint32_t size = source_.size();
	uint32_t end = cur_.end;
	if (legacy_comment_bytes_)
	{
		// Opaque comments can jump straight to their next delimiter.
		// Each escaped new-line advances the scan to a new physical line.
		for (;;)
		{
			const auto* found = static_cast<const unsigned char*>(
				std::memchr(text + end, block ? '*' : '\n', size - end));
			const uint32_t last = found == nullptr ? size : static_cast<uint32_t>(found - text);
			if (block || found == nullptr || !reader_.spliced_new_line(end, last, true))
			{
				token_end_ = last;
				cur_ = reader_.logical(last, true);
				return;
			}
			end = last + 1;
		}
	}
	const uint8_t wanted = block ? kBlockCommentByte : kLineCommentByte;
	while (end < size && (kByteClasses[text[end]] & wanted) != 0)
		++end;
	token_end_ = end;
	cur_ = reader_.logical(end);
}

void PPLexer::skip_block_comment()
{
	for (;;)
	{
		if (cur_.code_point == kEndOfSource)
			throw SourceError(token_begin_, "unterminated block comment");
		if (cur_.code_point != '*')
		{
			skip_comment_bytes(true);
			continue;
		}
		skip_comment(cur_);
		if (cur_.code_point == '/')
		{
			skip(cur_);
			return;
		}
	}
}

// ---- identifiers --------------------------------------------------------------

bool PPLexer::read_universal_character_name(const SourceChar& backslash, UniversalCharacterName& ucn) const
{
	SourceChar c = peek_after(backslash);
	const bool named = c.code_point == 'N' && cxx23_;
	if (!named && c.code_point != 'u' && c.code_point != 'U')
		return false;

	const bool braced = cxx23_ && c.code_point != 'U' && peek_after(c).code_point == '{';
	uint32_t value = 0;
	uint32_t length = 2;
	if (braced)
	{
		c = peek_after(c);
		++length;
		std::string name;
		for (;;)
		{
			c = peek_after(c);
			++length;
			if (c.code_point == '}')
				break;
			if (named)
			{
				// All names in the UCD are ASCII. Bound storage even for
				// malformed tokens or unterminated preprocessing directives.
				if (c.code_point < ' ' || c.code_point > '~' || name.size() == 128)
					return false;
				name.push_back(static_cast<char>(c.code_point));
			}
			else
			{
				if (!IsHexDigit(c.code_point) || value > 0x10ffffu / 16)
					return false;
				value = (value << 4) | static_cast<uint32_t>(HexDigitValue(c.code_point));
			}
		}
		if (length == 4 || (named && !unicode::NamedCharacter(name.data(), name.size(), value)))
			return false;
	}
	else
	{
		if (named)
			return false;
		const unsigned digits = c.code_point == 'u' ? 4 : 8;
		for (unsigned i = 0; i < digits; ++i)
		{
			c = peek_after(c);
			if (!IsHexDigit(c.code_point))
				return false;
			value = (value << 4) | static_cast<uint32_t>(HexDigitValue(c.code_point));
		}
		length += digits;
	}
	ucn.length = length;
	ucn.value = value;
	ucn.begin = backslash.begin;
	ucn.end = c.end;
	return true;
}

void PPLexer::take_ucn(const UniversalCharacterName& ucn, const SourceChar& decoded)
{
	if (macro_spelling_ != nullptr)
	{
		// Track the portions of the normalized token between escapes. The
		// original escape is needed only when stringifying a macro argument.
		make_dirty();
		if ((token_.spelling_flags & kWrittenMacroSpelling) == 0)
		{
			token_.spelling_flags |= kWrittenMacroSpelling;
			macro_spelling_->text.clear();
			macro_spelling_->normalized_prefix = 0;
		}
		macro_spelling_->text.append(scratch_, macro_spelling_->normalized_prefix, std::string::npos);
		if (ucn.end - ucn.begin == ucn.length)
			macro_spelling_->text.append(reinterpret_cast<const char*>(bytes() + ucn.begin), ucn.length);
		else
			for (SourceChar c = reader_.logical(ucn.begin); c.begin < ucn.end; c = peek_after(c))
				macro_spelling_->text.push_back(static_cast<char>(c.code_point));
		macro_spelling_->normalized_prefix = scratch_.size() + Utf8EncodedLength(decoded.code_point);
	}
	take(decoded);
}

TokenSpelling PPLexer::written_macro_spelling()
{
	std::string& written = macro_spelling_->text;
	written.append(scratch_, macro_spelling_->normalized_prefix, std::string::npos);
	macro_spelling_->normalized_prefix = scratch_.size();
	return TokenSpelling{ written.data(), static_cast<uint32_t>(written.size()) };
}

SourceChar PPLexer::ucn_outside_literal(const UniversalCharacterName& ucn) const
{
	// [lex.charset] 2.3p2: outside literals a universal-character-name may
	// not designate a surrogate, a control character or a member of the
	// basic source character set.
	if (!IsUniversalCharacterValue(ucn.value) || IsControlCharacter(static_cast<int32_t>(ucn.value)) ||
		IsBasicSourceCharacter(static_cast<int32_t>(ucn.value)))
	{
		throw SourceError(ucn.begin, "invalid universal character value");
	}
	return SourceChar{ static_cast<int32_t>(ucn.value), ucn.begin, ucn.end };
}

bool PPLexer::take_identifier_suffix()
{
	SourceChar first = cur_;
	const bool escaped = first.code_point == '\\';
	UniversalCharacterName ucn;
	if (escaped)
	{
		if (assembler_ || !read_universal_character_name(first, ucn))
			return false;
		first = ucn_outside_literal(ucn);
	}
	const int32_t point = first.code_point;
	unicode::CharacterProperties properties{};
	if (unicode_identifiers_ && point >= 0x80)
	{
		properties = unicode::Properties(point);
		if (!properties.identifier_start(cxx23_))
			return false;
	}
	else if (!IsIdentifierStart(point) && !(point == '$' && dollar_identifiers_))
		return false;
	if (escaped)
		take_ucn(ucn, first);
	else
		take(first);
	if (unicode_identifiers_)
	{
		unicode::NfcCheck check;
		if (!check.append(point, properties))
			throw SourceError(first.begin, "identifier is not in Unicode Normalization Form C");
		take_unicode_identifier_tail(check);
	}
	else
		while (take_identifier_continue())
		{
		}
	return true;
}

bool PPLexer::take_identifier_continue()
{
	if (cur_.code_point == '\\')
	{
		UniversalCharacterName ucn;
		if (assembler_ || !read_universal_character_name(cur_, ucn))
			return false;
		const SourceChar c = ucn_outside_literal(ucn);
		if (!is_identifier_continue(c.code_point))
		{
			if (c_edition_ == CEdition::C99)
				throw SourceError(ucn.begin, "universal character name is outside the C99 identifier ranges");
			return false;
		}
		take_ucn(ucn, c);
		return true;
	}
	if (!is_identifier_continue(cur_.code_point) && !(cur_.code_point == '$' && dollar_identifiers_))
		return false;
	take(cur_);
	return true;
}

bool PPLexer::is_identifier_continue(int32_t code_point) const
{
	if (code_point >= 0x80 && unicode_identifiers_)
		return unicode::Properties(code_point).identifier_continue(cxx23_);
	return IsIdentifierContinue(code_point, c_edition_ == CEdition::C99);
}

// Extends a spelling that is still a view of the source over the letters,
// digits and underscores that directly follow it (the image ends with a
// byte that is none of them). Whether the identifier is then complete: it
// is where the next byte is its own character.
bool PPLexer::take_identifier_bytes()
{
	if (__builtin_expect(dirty_ || cur_.begin != clean_end_, 0))
		return false;
	const unsigned char* const text = bytes();
	const unsigned char* cursor = text + clean_end_;
	unsigned char byte, classification;
	if (byte_classes_.empty())
	{
		do
		{
			byte = *cursor++;
			classification = kByteClasses[byte];
		} while ((classification & kIdentifierByte) != 0);
	}
	else
	{
        uint32_t at = clean_end_;
        const auto hint=lexical_hint_end(lexical_hints_.identifiers,token_begin_);
        if(hint!=kNoOffset && hint>=at) at=hint;
        while (at < source_.size() && (byte_classes_[at] == cxc::gpu_compile::ByteClass::identifier ||
			byte_classes_[at] == cxc::gpu_compile::ByteClass::digit))
			++at;
		byte = text[at];
		classification = kByteClasses[byte];
		cursor = text + at + 1;
	}
	const auto end = static_cast<uint32_t>(cursor - text - 1);
	if (end != clean_end_)
	{
		clean_end_ = end;
		token_end_ = end;
		// The byte table identifies characters unaffected by phases 1 and 2.
		// A zero byte may be the terminator, which the reader handles.
		cur_ = classification && byte ? SourceChar{ byte, end, end + 1 } : reader_.logical(end);
	}
	return classification != 0 && (byte != '$' || !dollar_identifiers_);
}

const PPToken& PPLexer::lex_identifier_or_prefixed_literal()
{
	take(cur_);
	if (!take_identifier_bytes())
	{
		if (unicode_identifiers_)
		{
			// The byte loop has already checked the ASCII prefix. Only
			// its final character can compose with an upcoming mark.
			const unsigned char last = dirty_ ? scratch_.back() : bytes()[clean_end_ - 1];
			unicode::NfcCheck check;
			check.append(last, {});
			take_unicode_identifier_tail(check);
		}
		else
			while (take_identifier_continue())
			{
			}
	}

	// An identifier that spells an encoding prefix, directly followed by a
	// quote, begins a literal instead ([lex.pptoken] 2.5p3 for raw strings).
	if (__builtin_expect(cur_.code_point == '"', 0))
	{
		if (is_encoding_prefix())
			return lex_quoted_literal(PPTokenKind::StringLiteral, PPTokenKind::UserDefinedStringLiteral);
		if (!c_source_ && is_raw_string_prefix())
			return lex_raw_string_literal();
	}
	else if (__builtin_expect(cur_.code_point == '\'', 0) && is_character_prefix())
	{
		return lex_quoted_literal(PPTokenKind::CharacterLiteral, PPTokenKind::UserDefinedCharacterLiteral);
	}

	const uint8_t punctuator = c_source_ ? kNoPunctuator : identifier_like_operator();
	if (__builtin_expect(punctuator != kNoPunctuator, 0) &&
		!(keyword_macros_ &&
			(IsPunctuator(punctuator, TokenKind::KW_NEW) || IsPunctuator(punctuator, TokenKind::KW_DELETE))))
		return finish(PPTokenKind::PreprocessingOpOrPunc, punctuator);
	return finish(PPTokenKind::Identifier);
}

const PPToken& PPLexer::lex_backslash()
{
	UniversalCharacterName ucn;
	if (assembler_ || !read_universal_character_name(cur_, ucn))
	{
		take(cur_);
		return finish(PPTokenKind::NonWhitespaceCharacter);
	}

	const SourceChar c = ucn_outside_literal(ucn);
	if (unicode_identifiers_)
		return lex_unicode_identifier(c, &ucn);
	take_ucn(ucn, c);
	if (!IsIdentifierStart(c.code_point, c_edition_ == CEdition::C99))
	{
		if (c_edition_ == CEdition::C99)
			throw SourceError(ucn.begin, "universal character name cannot start a C99 identifier");
		return finish(PPTokenKind::NonWhitespaceCharacter);
	}
	while (take_identifier_continue())
	{
	}
	return finish(PPTokenKind::Identifier);
}

const PPToken& PPLexer::lex_unicode_identifier(const SourceChar& first, const UniversalCharacterName* ucn)
{
	const char32_t point = first.code_point;
	const unicode::CharacterProperties properties = unicode::Properties(point);
	if (ucn != nullptr)
		take_ucn(*ucn, first);
	else
		take(first);
	if (!properties.identifier_start(cxx23_))
		return finish(PPTokenKind::NonWhitespaceCharacter);

	unicode::NfcCheck check;
	if (!check.append(point, properties))
		throw SourceError(token_begin_, "identifier is not in Unicode Normalization Form C");
	take_unicode_identifier_tail(check);
	return finish(PPTokenKind::Identifier);
}

void PPLexer::take_unicode_identifier_tail(unicode::NfcCheck& check)
{
	for (;;)
	{
		SourceChar next = cur_;
		const bool escaped = next.code_point == '\\';
		UniversalCharacterName ucn;
		if (escaped)
		{
			if (assembler_ || !read_universal_character_name(next, ucn))
				break;
			next = ucn_outside_literal(ucn);
		}
		const int32_t point = next.code_point;
		unicode::CharacterProperties properties{};
		if (point >= 0x80)
		{
			properties = unicode::Properties(point);
			if (!properties.identifier_continue(cxx23_))
				break;
		}
		else if (!IsAsciiNondigit(point) && !IsAsciiDigit(point) && !(point == '$' && dollar_identifiers_))
			break;
		if (!check.append(point, properties))
			throw SourceError(token_begin_, "identifier is not in Unicode Normalization Form C");
		if (escaped)
			take_ucn(ucn, next);
		else
			take(next);
	}
	if (!check.normalized())
		throw SourceError(token_begin_, "identifier is not in Unicode Normalization Form C");
}

// ---- pp-numbers -----------------------------------------------------------------

// Extends a spelling that is still a view of the source over the decimal
// digits that directly follow it.
void PPLexer::take_digit_bytes()
{
	if (__builtin_expect(dirty_ || cur_.begin != clean_end_, 0))
		return;
	const unsigned char* const text = bytes();
	uint32_t end = clean_end_;
    if(!byte_classes_.empty()) {
        const auto hint=lexical_decimal_hint_end(lexical_hints_.decimal_digits,end);
        if(hint!=kNoOffset) end=hint;
    }
	while (byte_classes_.empty() ? text[end] >= '0' && text[end] <= '9'
		: end < source_.size() && byte_classes_[end] == cxc::gpu_compile::ByteClass::digit)
		++end;
	if (end == clean_end_)
		return;
	clean_end_ = end;
	token_end_ = end;
	cur_ = reader_.logical(end);
}

const PPToken& PPLexer::lex_pp_number()
{
	// digit | `.` digit
	if (cur_.code_point == '.')
		take(cur_);
	take(cur_);

	for (;;)
	{
		take_digit_bytes();
		const int32_t c = cur_.code_point;
		if (c == 'e' || c == 'E' || (binary_exponents_ && (c == 'p' || c == 'P')))
		{
			// pp-number `e` sign / pp-number `E` sign
			const SourceChar sign = peek_after(cur_);
			take(cur_);
			if (sign.code_point == '+' || sign.code_point == '-')
				take(sign);
		}
		else if (c == '.')
		{
			take(cur_);
		}
		else if (digit_separators_ && c == '\'')
		{
			// A quote and the following nondigit form one pp-number
			// production. A sign cannot follow an e taken in that pair.
			const SourceChar next = peek_after(cur_);
			if (!is_identifier_continue(next.code_point))
				return finish(PPTokenKind::PPNumber);
			take(cur_);
			take(next);
		}
		else if (!take_identifier_continue())
		{
			return finish(PPTokenKind::PPNumber);
		}
	}
}
