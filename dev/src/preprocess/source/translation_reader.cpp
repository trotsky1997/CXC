#include "preprocess/source/translation_reader.h"

#include "support/unicode/utf8.h"

namespace {

// [lex.trigraph] 2.4: the character a `??x` trigraph stands for, or 0.
int TrigraphReplacement(unsigned char third)
{
	switch (third)
	{
	case '=':
		return '#';
	case '/':
		return '\\';
	case '\'':
		return '^';
	case '(':
		return '[';
	case ')':
		return ']';
	case '!':
		return '|';
	case '<':
		return '{';
	case '>':
		return '}';
	case '-':
		return '~';
	default:
		return 0;
	}
}

bool SpliceWhitespace(unsigned char byte)
{
	return byte == ' ' || byte == '\t' || byte == '\v' || byte == '\f';
}

} // namespace

uint32_t TranslationReader::skip_line_splices(uint32_t offset) const
{
	// Trigraphs are replaced (phase 1) before splicing (phase 2), so `??/`
	// followed by a new-line splices just like a backslash does.
	while (offset < size_)
	{
		uint32_t end = 0;
		if (bytes_[offset] == '\\')
			end = splice_end(offset, offset + 1);
		else if (trigraphs_ && size_ - offset >= 3 && bytes_[offset] == '?' && bytes_[offset + 1] == '?' &&
			bytes_[offset + 2] == '/')
			end = splice_end(offset, offset + 3);
		if (end == 0)
			return offset;
		offset = end;
	}
	return offset;
}

uint32_t TranslationReader::splice_end(uint32_t backslash, uint32_t after) const
{
	uint32_t offset = after;
	if (spaced_splices_)
		while (offset < size_ && SpliceWhitespace(bytes_[offset]))
			++offset;
	const bool spaced = offset != after;
	if (crlf_splices_ && offset < size_ && bytes_[offset] == '\r')
		++offset;
	if (offset == size_ || bytes_[offset] != '\n')
		return 0;
	if (spaced)
		record_spaced_splice(backslash);
	return offset + 1;
}

bool TranslationReader::spliced_new_line(uint32_t from, uint32_t newline, bool consumed) const
{
	if (!translate_)
		return false;
	uint32_t end = newline;
	if (crlf_splices_ && end > from && bytes_[end - 1] == '\r')
		--end;
	const uint32_t adjacent = end;
	if (spaced_splices_)
		while (end > from && SpliceWhitespace(bytes_[end - 1]))
			--end;
	uint32_t width = 0;
	if (end > from && bytes_[end - 1] == '\\')
		width = 1;
	else if (trigraphs_ && end - from >= 3 && bytes_[end - 3] == '?' && bytes_[end - 2] == '?' &&
		bytes_[end - 1] == '/')
		width = 3;
	if (width != 0 && consumed && end != adjacent)
		record_spaced_splice(end - width);
	return width != 0;
}

void TranslationReader::record_spaced_splice(uint32_t offset) const
{
	// Lookahead can revisit a splice. First visits are in physical order.
	auto* offsets = spaced_splice_offsets_;
	if (offsets != nullptr && (offsets->empty() || offsets->back() < offset))
		offsets->push_back(offset);
}

SourceChar TranslationReader::logical_slow(uint32_t offset, bool comment) const
{
	if (!translate_)
		return raw(offset);
	offset = skip_line_splices(offset);
	if (offset >= size_)
		return SourceChar{ kEndOfSource, size_, size_ };

	const unsigned char byte = bytes_[offset];
	if (byte == '?' && trigraphs_ && size_ - offset >= 3 && bytes_[offset + 1] == '?')
	{
		if (int replacement = TrigraphReplacement(bytes_[offset + 2]))
			return SourceChar{ replacement, offset, offset + 3 };
	}
	if (byte < 0x80 || comment)
		return SourceChar{ byte, offset, offset + 1 };
	return decode_multibyte(offset);
}

SourceChar TranslationReader::raw_slow(uint32_t offset) const
{
	if (offset >= size_)
		return SourceChar{ kEndOfSource, size_, size_ };
	return decode_multibyte(offset);
}

SourceChar TranslationReader::decode_multibyte(uint32_t offset) const
{
	Utf8Decoded decoded = DecodeUtf8(bytes_ + offset, size_ - offset);
	if (decoded.status == Utf8DecodeStatus::Ok)
		return SourceChar{ static_cast<int32_t>(decoded.code_point), offset, offset + decoded.length };

	// Source buffers contain UTF-8. A stray continuation byte is not an
	// alternate single-byte encoding or a valid source character.
	throw SourceError(offset, DescribeUtf8DecodeStatus(decoded.status));
}
