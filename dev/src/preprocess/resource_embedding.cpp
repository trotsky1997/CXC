#include "preprocess/preprocessor.h"
#include "preprocess/source/tu_dependency_facts.h"
#include "preprocess/source/embedded_resource.h"

#if __STDC_HOSTED__
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#else
#include <cx/filesystem_path_native.hpp>
#endif

#include <algorithm>
#include <array>
#include <cerrno>
#include <cstring>
#include <limits>

namespace {

#ifdef _WIN32
const int kResourceFlags = O_RDONLY | O_BINARY;
#elif __STDC_HOSTED__
const int kResourceFlags = O_RDONLY | O_NONBLOCK;
#endif

bool IsPunctuatorToken(const PPToken& token, TokenKind kind)
{
	return token.kind == PPTokenKind::PreprocessingOpOrPunc && IsPunctuator(token.punctuator, kind);
}

enum class Parameter : uint8_t
{
	Limit,
	Offset,
	Prefix,
	Suffix,
	IfEmpty,
	Count
};

struct TokenRange
{
	std::size_t first;
	std::size_t last;
};

class LimitTokens final : public PPTokenCursor
{
public:
	LimitTokens(const std::vector<PPToken>& tokens, TokenRange range)
		: tokens_(tokens), current_(range.first), end_(range.last)
	{
		eof_.kind = PPTokenKind::EndOfFile;
		eof_.spelling = "";
	}

	const PPToken& next() override { return current_ == end_ ? eof_ : tokens_[current_++]; }

private:
	const std::vector<PPToken>& tokens_;
	std::size_t current_;
	std::size_t end_;
	PPToken eof_{};
};

std::string ReadResourceName(const std::vector<PPToken>& tokens, std::size_t& i, bool& angle, uint32_t location)
{
	if (tokens.empty())
		throw PreprocessError(location, "expected an embed resource name");
	const PPToken& first = tokens[i++];
	if (first.kind == PPTokenKind::HeaderName || (first.kind == PPTokenKind::StringLiteral && first.spelling[0] == '"'))
	{
		angle = first.spelling[0] == '<';
		if (first.length > 2)
			return std::string(first.spelling + 1, first.length - 2);
	}
	else if (IsPunctuatorToken(first, TokenKind::OP_LT))
	{
		angle = true;
		std::string name;
		while (i < tokens.size())
		{
			const PPToken& token = tokens[i++];
			if (IsPunctuatorToken(token, TokenKind::OP_GT))
			{
				if (!name.empty() && name.find('>') == std::string::npos)
					return name;
				break;
			}
			if ((token.flags & kLeadingSpace) != 0)
				name.push_back(' ');
			name.append(token.spelling, token.length);
		}
	}
	throw PreprocessError(location, "expected a nonempty embed resource name");
}

Parameter ReadParameterName(const std::vector<PPToken>& tokens, std::size_t& i, uint32_t location)
{
	const PPToken& token = tokens[i++];
	if (token.kind != PPTokenKind::Identifier)
		throw PreprocessError(location, "expected an embed parameter");
	if (i < tokens.size() && IsPunctuatorToken(tokens[i], TokenKind::OP_COLON2))
	{
		if (++i == tokens.size() || tokens[i++].kind != PPTokenKind::Identifier)
			throw PreprocessError(location, "expected a name after the embed parameter namespace");
		return Parameter::Count;
	}

	const char* name = token.spelling;
	uint32_t length = token.length;
	if (length > 4 && std::memcmp(name, "__", 2) == 0 && std::memcmp(name + length - 2, "__", 2) == 0)
	{
		name += 2;
		length -= 4;
	}
	if (length == 5 && std::memcmp(name, "limit", 5) == 0)
		return Parameter::Limit;
	if (length == 6 && std::memcmp(name, "offset", 6) == 0)
		return Parameter::Offset;
	if (length == 6 && std::memcmp(name, "prefix", 6) == 0)
		return Parameter::Prefix;
	if (length == 6 && std::memcmp(name, "suffix", 6) == 0)
		return Parameter::Suffix;
	if (length == 8 && std::memcmp(name, "if_empty", 8) == 0)
		return Parameter::IfEmpty;
	return Parameter::Count;
}

TokenRange ReadParameterTokens(const std::vector<PPToken>& tokens, std::size_t& i, uint32_t location)
{
	if (i == tokens.size() || !IsPunctuatorToken(tokens[i], TokenKind::OP_LPAREN))
		return { i, i };
	++i;
	const std::size_t start = i;
	std::vector<TokenKind> closers;
	for (; i < tokens.size(); ++i)
	{
		const PPToken& token = tokens[i];
		if (IsPunctuatorToken(token, TokenKind::OP_LPAREN))
			closers.push_back(TokenKind::OP_RPAREN);
		else if (IsPunctuatorToken(token, TokenKind::OP_LSQUARE))
			closers.push_back(TokenKind::OP_RSQUARE);
		else if (IsPunctuatorToken(token, TokenKind::OP_LBRACE))
			closers.push_back(TokenKind::OP_RBRACE);
		else if (IsPunctuatorToken(token, TokenKind::OP_RPAREN) || IsPunctuatorToken(token, TokenKind::OP_RSQUARE) ||
			IsPunctuatorToken(token, TokenKind::OP_RBRACE))
		{
			if (closers.empty() && IsPunctuatorToken(token, TokenKind::OP_RPAREN))
				return { start, i++ };
			if (closers.empty() || !IsPunctuatorToken(token, closers.back()))
				throw PreprocessError(location, "unbalanced tokens in an embed parameter");
			closers.pop_back();
		}
	}
	throw PreprocessError(location, "missing closing delimiter in an embed parameter");
}

std::vector<PPToken> CopyTokens(const std::vector<PPToken>& tokens, TokenRange range)
{
	return { tokens.begin() + range.first, tokens.begin() + range.last };
}

bool ResourceSize(const std::string& path, uint64_t& size)
{
#if __STDC_HOSTED__
	struct stat info;
	if (stat(path.c_str(), &info) != 0 || !S_ISREG(info.st_mode))
		return false;
	size = static_cast<uint64_t>(info.st_size);
#else
	cx_fs_info info{};
	if (cx_fs_status(path.c_str(), path.size(), true, &info) != 0 || info.type != CX_FS_REGULAR)
		return false;
	size = info.size;
#endif
	return true;
}

// The full file is the invalidation unit, even for limit/offset and
// __has_embed. Use the opened descriptor's identity and hand exactly
// those bytes to tokenization. Larger inputs retain the streaming path
// and can compile, but cannot produce reusable dependency evidence.
bool ReadEmbedSnapshot(const std::string& path, uint64_t extent, std::string& snapshot,
                       NativeTuDependencyFacts& facts)
{
    if (extent > 16u * 1024 * 1024)
        return false;
    std::string bytes(static_cast<std::size_t>(extent), '\0');
#if __STDC_HOSTED__
#ifdef _WIN32
    // This identity must be volume/file-index based on Windows.
    return false;
#else
    const int fd = open(path.c_str(), kResourceFlags);
    if (fd < 0)
        return false;
    struct Close { int fd; ~Close() { close(fd); } } owner{fd};
    struct stat st{};
    if (fstat(fd, &st) != 0 || !S_ISREG(st.st_mode) || static_cast<uint64_t>(st.st_size) != extent)
        return false;
    const uint64_t device = st.st_dev, inode = st.st_ino;
    std::size_t at = 0;
    while (at < bytes.size()) {
        const auto n = read(fd, bytes.data() + at, bytes.size() - at);
        if (n < 0 && errno == EINTR)
            continue;
        if (n <= 0)
            return false;
        at += static_cast<std::size_t>(n);
    }
    char trailing;
    if (read(fd, &trailing, 1) != 0)
        return false;
#endif
#else
    cxc::support::NativeRegularInput input(path);
    if (!input.file() || input.info().size != extent)
        return false;
    const uint64_t device = input.info().device, inode = input.info().inode;
    char trailing;
    if ((!bytes.empty() && std::fread(bytes.data(), 1, bytes.size(), input.file()) != bytes.size()) ||
        std::fread(&trailing, 1, 1, input.file()) != 0 || !std::feof(input.file()) || std::ferror(input.file()))
        return false;
#endif
#if !defined(_WIN32)
    facts.content(device, inode, bytes);
    facts.input(path, device, inode, true);
    snapshot = std::move(bytes);
    return true;
#endif
}

struct DecimalByte
{
	char text[4];
	uint8_t length;
};

std::array<DecimalByte, 256> DecimalBytes()
{
	std::array<DecimalByte, 256> result{};
	for (unsigned i = 0; i < result.size(); ++i)
	{
		DecimalByte& byte = result[i];
		if (i >= 100)
			byte.text[byte.length++] = static_cast<char>('0' + i / 100);
		if (i >= 10)
			byte.text[byte.length++] = static_cast<char>('0' + i / 10 % 10);
		byte.text[byte.length++] = static_cast<char>('0' + i % 10);
	}
	return result;
}

} // namespace

struct Preprocessor::EmbedOperand
{
	std::string name;
	std::array<TokenRange, static_cast<std::size_t>(Parameter::Count)> parameters{};
	uint64_t limit = std::numeric_limits<uint64_t>::max();
	uint64_t offset = 0;
	uint64_t count(uint64_t size) const { return offset < size ? std::min(limit, size - offset) : 0; }
	bool angle = false;
	bool supported = true;

	TokenRange range(Parameter parameter) const { return parameters[static_cast<std::size_t>(parameter)]; }
};

Preprocessor::EmbedOperand Preprocessor::parse_embed(const std::vector<PPToken>& tokens, uint32_t location)
{
	EmbedOperand result;
	std::size_t i = 0;
	result.name = ReadResourceName(tokens, i, result.angle, location);
	while (i < tokens.size())
	{
		const Parameter parameter = ReadParameterName(tokens, i, location);
		const bool has_arguments = i < tokens.size() && IsPunctuatorToken(tokens[i], TokenKind::OP_LPAREN);
		const TokenRange range = ReadParameterTokens(tokens, i, location);
		if (parameter == Parameter::Count || (parameter == Parameter::Offset && modes_.language < 29))
		{
			result.supported = false;
			continue;
		}
		if (!has_arguments)
			throw PreprocessError(location, "embed parameter requires parentheses");
		TokenRange& slot = result.parameters[static_cast<std::size_t>(parameter)];
		if (slot.first != 0)
			throw PreprocessError(location, "duplicate embed parameter");
		slot = range;
	}
	for (Parameter field : { Parameter::Limit, Parameter::Offset })
	{
		const TokenRange range = result.range(field);
		if (range.first == 0)
			continue;
		LimitTokens cursor(tokens, range);
		const auto bound = evaluator_.evaluate_embed_limit(cursor);
		if (bound.status != ControllingExpressionStatus::Valid ||
			(!bound.value.is_unsigned && static_cast<int64_t>(bound.value.bits) < 0))
			throw PreprocessError(location,
				field == Parameter::Limit ? "embed limit requires a nonnegative integer preprocessing expression"
										  : "embed offset requires a nonnegative integer preprocessing expression");
		if (field == Parameter::Limit)
			result.limit = bound.value.bits;
		else
			result.offset = bound.value.bits;
	}
	return result;
}

bool Preprocessor::find_embed(const EmbedOperand& operand, std::string& path, uint64_t& size, std::string& snapshot)
{
    const auto available = [&](const std::string& candidate, const char* group, int32_t index) {
        const bool found = ResourceSize(candidate, size);
        if (dependency_facts_ && dependency_facts_->complete) {
            dependency_facts_->probe(candidate, found);
            if (found && !ReadEmbedSnapshot(candidate, size, snapshot, *dependency_facts_))
                dependency_facts_->complete = false;
        }
        if (include_trace_)
            include_trace_->candidate(*this, candidate, group, index, found, false, nullptr);
        return found;
    };
	if (operand.name.find('\0') != std::string::npos)
		return false;
	if (operand.name.front() == '/')
		return available(path = operand.name, "absolute", -1);
	if (!operand.angle)
	{
		const std::string& current = source_.current_inclusion().entry_name();
		const std::size_t slash = current.rfind('/');
		path.assign(current, 0, slash == std::string::npos ? 0 : slash + 1);
		path += operand.name;
		if (available(path, "relative", -1))
			return true;
	}
	int32_t index = 0;
	for (const std::string& directory : embed_paths_)
	{
		path = directory;
		if (!path.empty() && path.back() != '/')
			path.push_back('/');
		path += operand.name;
		if (available(path, "resource", index++))
			return true;
	}
	return false;
}

unsigned Preprocessor::has_embed(const std::vector<PPToken>& tokens, uint32_t location)
{
    if (dependency_facts_) dependency_facts_->resource_embed = true;
	const EmbedOperand operand = parse_embed(tokens, location);
	if (include_trace_)
		include_trace_->request(*this, location, "has-embed", operand.name, operand.angle, false, -1);
	std::string path, snapshot;
	uint64_t size;
	if (!operand.supported || !find_embed(operand, path, size, snapshot)) {
        if (include_trace_)
            include_trace_->result(*this, operand.supported ? "absent" : "unsupported", path, nullptr);
        // An unsupported operand or a failed search is not proof of absence.
        if (dependency_facts_) dependency_facts_->complete = false;
		return 0;
    }
	if (include_trace_)
		include_trace_->resource(*this, operand.count(size) ? "present" : "empty", path, size, operand.offset, operand.count(size));
	embed_dependencies_.emplace_back(std::move(path), in_system_header(location));
	return operand.count(size) == 0 ? 2 : 1;
}

void Preprocessor::run_embed(const PPToken& directive)
{
    if (dependency_facts_) dependency_facts_->resource_embed = true;
	if (modes_.language == 0 && !allow_c_extension(directive.begin, CEdition::C23, "#embed is a C23 extension"))
		throw PreprocessError(directive.begin, "#embed requires C23");

	source_.request_header_name();
	const PPToken first = source_.next_in_line();
	line_tokens_.clear();
	if (first.kind != PPTokenKind::NewLine)
	{
		source_.begin_line_input(&first);
		directive_expander_->set_controlling_expression(true);
		directive_expander_->set_embed_operand(true);
		read_replaced_line(line_tokens_);
		directive_expander_->set_embed_operand(false);
		directive_expander_->set_controlling_expression(false);
		source_.end_line_input();
	}
	const EmbedOperand operand = parse_embed(line_tokens_, directive.begin);
	if (include_trace_)
		include_trace_->request(*this, directive.begin, "embed", operand.name, operand.angle, false,
			first.kind != PPTokenKind::HeaderName);
	if (!operand.supported)
	{
		if (include_trace_)
			include_trace_->result(*this, "unsupported", {}, nullptr);
		throw PreprocessError(directive.begin, "unsupported embed parameter");
	}
	std::string path, snapshot;
	uint64_t size;
	if (!find_embed(operand, path, size, snapshot))
	{
		if (include_trace_)
			include_trace_->result(*this, "missing", path, nullptr);
		throw PreprocessError(directive.begin, "embed resource not found");
	}
	if (include_trace_)
		include_trace_->resource(*this, operand.count(size) ? "embedded" : "empty", path, size, operand.offset, operand.count(size));

	size = operand.count(size);
	std::vector<PPToken> prefix = CopyTokens(
		line_tokens_, operand.range(size ? Parameter::Prefix : Parameter::IfEmpty));
	std::vector<PPToken> suffix;
	if (size != 0)
		suffix = CopyTokens(line_tokens_, operand.range(Parameter::Suffix));
	if (size != 0 || !prefix.empty())
		source_.embed(std::unique_ptr<EmbeddedResource>(
			new EmbeddedResource(path, operand.offset, size, directive.begin, std::move(prefix), std::move(suffix), std::move(snapshot))));
	embed_dependencies_.emplace_back(std::move(path), in_system_header(directive.begin));
}

EmbeddedResource::EmbeddedResource(const std::string& path, uint64_t offset, uint64_t size, uint32_t location,
	std::vector<PPToken> prefix, std::vector<PPToken> suffix, std::string snapshot)
	: prefix_(std::move(prefix)), suffix_(std::move(suffix)),
#if __STDC_HOSTED__
	  fd_(size == 0 || !snapshot.empty() ? -1 : open(path.c_str(), kResourceFlags)),
#else
	  input_(path, size != 0 && snapshot.empty()),
#endif
	  snapshot_(std::move(snapshot)), unread_(size), location_(location)
{
    if (!snapshot_.empty()) {
        if (size && (offset > snapshot_.size() || size > snapshot_.size() - offset))
            throw PreprocessError(location_, "inconsistent embed resource extent");
        snapshot_cursor_ = static_cast<std::size_t>(offset);
        return;
    }
#if __STDC_HOSTED__
	if (size != 0 && fd_ < 0)
		throw PreprocessError(location_, "cannot open embed resource");
	if (size != 0 && offset != 0 && lseek(fd_, static_cast<off_t>(offset), SEEK_SET) == -1)
	{
		close(fd_);
		throw PreprocessError(location_, "cannot seek in embed resource");
	}
#else
	if (size != 0 && !input_.file())
		throw PreprocessError(location_, "cannot open embed resource");
	if (size != 0 && offset != 0 && (offset > 0x7fffffffffffffffULL ||
		::cx_fseek64(input_.file(), static_cast<long long>(offset), SEEK_SET) != 0))
		throw PreprocessError(location_, "cannot seek in embed resource");
#endif
}

EmbeddedResource::~EmbeddedResource()
{
#if __STDC_HOSTED__
	if (fd_ >= 0)
		close(fd_);
#endif
}

unsigned char EmbeddedResource::read_byte()
{
    if (!snapshot_.empty()) {
        --unread_;
        return static_cast<unsigned char>(snapshot_[snapshot_cursor_++]);
    }
	if (byte_cursor_ == bytes_buffered_)
	{
		const std::size_t count = static_cast<std::size_t>(std::min<uint64_t>(bytes_.size(), unread_));
#if __STDC_HOSTED__
		ssize_t received;
		do
		{
			received = read(fd_, bytes_.data(), count);
		} while (received < 0 && errno == EINTR);
		if (received <= 0)
#else
		const auto received = std::fread(bytes_.data(), 1, count, input_.file());
		if (received == 0)
#endif
			throw PreprocessError(location_, "cannot read embed resource");
		bytes_buffered_ = static_cast<std::size_t>(received);
		unread_ -= bytes_buffered_;
		byte_cursor_ = 0;
	}
	return bytes_[byte_cursor_++];
}

bool EmbeddedResource::take_token(PPToken& token)
{
	if (parameter_cursor_ < prefix_.size())
	{
		token = prefix_[parameter_cursor_++];
		return true;
	}
	if (unread_ == 0 && byte_cursor_ == bytes_buffered_)
	{
		const std::size_t i = parameter_cursor_ - prefix_.size();
		if (i == suffix_.size())
			return false;
		token = suffix_[i];
		++parameter_cursor_;
		return true;
	}
	token = PPToken();
	token.begin = token.end = location_;
	if (needs_comma_)
	{
		token.kind = PPTokenKind::PreprocessingOpOrPunc;
		token.punctuator = PunctuatorOf(TokenKind::OP_COMMA);
		token.spelling = ",";
		token.length = 1;
	}
	else
	{
		static const auto decimal_bytes = DecimalBytes();
		const DecimalByte& byte = decimal_bytes[read_byte()];
		token.kind = PPTokenKind::PPNumber;
		token.spelling = byte.text;
		token.length = byte.length;
	}
	needs_comma_ = !needs_comma_;
	return true;
}

bool EmbeddedResource::next(PPToken& token)
{
	if (!take_token(token))
		return false;
	if (first_)
	{
		first_ = false;
		token.flags |= kStartOfLine | kLeadingSpace;
	}
	return true;
}
