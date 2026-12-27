// Output format of DebugPostTokenOutputStream from the CPPGM PA2 starter code
// (C) 2013 CPPGM Foundation www.cppgm.org. See NOTICE.

#include "lex/post_token_writer.h"

#include <cstring>

namespace {
namespace bytes = cxc::support::byte_output;

const std::size_t kFlushThreshold = 1 << 16;

const char* UserDefinedFormName(LiteralForm form)
{
	switch (form)
	{
	case LiteralForm::Integer:
		return "integer ";
	case LiteralForm::Floating:
		return "floating ";
	case LiteralForm::Character:
		return "character ";
	case LiteralForm::String:
		return "string ";
	case LiteralForm::Imaginary:
	case LiteralForm::BitInt:
		break;
	}
	return "";
}

} // namespace

PostTokenWriter::PostTokenWriter(Sink& out) : out_(out)
{}

PostTokenWriter::~PostTokenWriter()
{
	(void)flush();
}

bool PostTokenWriter::write(const PostToken& token)
{
	if (!good_)
		return false;
	switch (token.kind)
	{
	case PostTokenKind::Simple:
		append("simple ");
		append(token.source);
		append(" ");
		append(TokenKindName(token.simple));
		break;
	case PostTokenKind::Identifier:
		append("identifier ");
		append(token.source);
		break;
	case PostTokenKind::Literal:
		if (token.multicharacter)
		{
			// Multicharacter literals are outside PA2's literal set.
			append("invalid ");
			append(token.source);
			break;
		}
		append("literal ");
		append(token.source);
		append(" ");
		append_type_and_value(token);
		break;
	case PostTokenKind::UserDefinedLiteral:
		append("user-defined-literal ");
		append(token.source);
		append(" ");
		append(token.ud_suffix);
		append(" ");
		append(UserDefinedFormName(token.form));
		if (token.form == LiteralForm::Integer || token.form == LiteralForm::Floating)
			append_ud_prefix(token);
		else
			append_type_and_value(token);
		break;
	case PostTokenKind::Invalid:
		append("invalid ");
		append(token.source);
		break;
	case PostTokenKind::EndOfFile:
		append("eof");
		break;
	}
	buffer_.push_back('\n');
	return buffer_.size() < kFlushThreshold || flush();
}

bool PostTokenWriter::write_line(const std::string& text)
{
	if (!good_)
		return false;
	buffer_.append(text);
	buffer_.push_back('\n');
	return buffer_.size() < kFlushThreshold || flush();
}

bool PostTokenWriter::flush()
{
	if (!good_)
		return false;
	// Keep the existing batched owner and actual counted byte write.
	// Failure is sticky: no subsequent token serialization or retry.
	good_ = bytes::write_data(out_, buffer_.data(), buffer_.size()) && bytes::flush(out_);
	buffer_.clear();
	return good_;
}

void PostTokenWriter::append(const char* text)
{
	buffer_.append(text);
}

void PostTokenWriter::append(const char* text, uint32_t length)
{
	buffer_.append(text, length);
}

void PostTokenWriter::append_type_and_value(const PostToken& token)
{
	// `<type> <hexdump>` or `array of <n> <type> <hexdump>`.
	if (token.form == LiteralForm::String)
	{
		append("array of ");
		buffer_.append(std::to_string(token.elements));
		append(" ");
	}
	else if (token.form == LiteralForm::Imaginary)
		append("_Complex ");
	if (token.form == LiteralForm::BitInt)
	{
		if (token.type == FundamentalType::UnsignedInt)
			append("unsigned ");
		append("_BitInt(");
		buffer_.append(std::to_string(token.elements));
		append(")");
	}
	else
		append(FundamentalTypeName(token.type));
	append(" ");
	if (token.form == LiteralForm::Imaginary)
		buffer_.append(2 * static_cast<std::size_t>(token.size), '0');
	static const char kHexDigits[] = "0123456789ABCDEF";
	const std::size_t start = buffer_.size();
	buffer_.resize(start + 2 * static_cast<std::size_t>(token.size));
	char* out = &buffer_[start];
	for (uint32_t i = 0; i < token.size; ++i)
	{
		*out++ = kHexDigits[token.data[i] >> 4];
		*out++ = kHexDigits[token.data[i] & 0x0F];
	}
}

void PostTokenWriter::append_ud_prefix(const PostToken& token)
{
	// The literal's text without its ud-suffix.
	append(token.source.text, token.source.length - token.ud_suffix.length);
}
