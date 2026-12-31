#include "preprocess/source/source_stack.h"

#include <algorithm>

#include "preprocess/preprocess_error.h"
#include "preprocess/source/embedded_resource.h"

namespace {

PPToken EndToken(uint32_t location)
{
	PPToken token = PPToken();
	token.kind = PPTokenKind::EndOfFile;
	token.spelling = "";
	token.begin = location;
	token.end = location;
	return token;
}

} // namespace

SourceStack::SourceStack(SourceFiles& files, IdentifierTable& identifiers, Arena& arena, const PreprocessorNames& names,
	SourceFrameObserver& observer)
	: files_(files), identifiers_(identifiers), arena_(arena), names_(names), observer_(observer), token_(EndToken(0)),
	  peeked_(EndToken(0)), has_peeked_(false), line_mode_(false), line_ended_(false), allow_va_args_(false),
	  hosted_(false), directive_location_(0), tokens_read_(0)
{}

SourceStack::~SourceStack() = default;

void SourceStack::embed(std::unique_ptr<EmbeddedResource> resource)
{
	resource_ = std::move(resource);
	text_state_ = TextState::Embed;
}

void SourceStack::enter(SourceFile* file, std::string presumed_name, std::size_t conditional_depth,
	int32_t search_index, uint32_t included_at, bool system)
{
	const uint32_t parent = included_at != kNoLocation ? frames_.back()->inclusion : kNoInclusion;
	std::unique_ptr<SourceFrame> frame(new SourceFrame());
	frame->file = file;
	frame->inclusion = files_.enter(file, std::move(presumed_name), parent, included_at);
	SourceInclusion& inclusion = files_.inclusion(frame->inclusion);
	frame->base = inclusion.base;
	if (system)
		inclusion.system_from = inclusion.base;
	start_lexer(frame.get(), file, system);
	if (!file->buffer().physical_bytes().empty())
	{
		if (frame->lexer->execution_device_used() == cxc::gpu_compile::Device::gpu)
			++lexical_usage_.gpu_files;
		else
			++lexical_usage_.cpu_files;
	}
	frame->conditional_depth = conditional_depth;
	frame->search_index = search_index;
	frame->at_line_start = true;
	frame->guard_state = GuardState::Start;
	frame->guard = nullptr;
	frame->guard_depth = 0;
	frames_.push_back(std::move(frame));
}

void SourceStack::start_lexer(SourceFrame* frame, SourceFile* file, bool system)
{
	PPLexerOptions options;
	options.compile_device = compile_device_;
	options.c_source = identifiers_.language() == SourceLanguage::C;
	options.assembler = assembler_;
	options.unicode_literal_prefixes = unicode_literal_prefixes_;
	options.c_edition = c_edition_;
	options.line_comments = line_comments_ || system;
	options.digraphs = digraphs_;
	options.conditional_escapes = conditional_escapes_;
	options.cxx_edition = cxx_edition_;
	options.location_base = frame->base;
	options.header_names_on_request = true;
	options.binary_exponents = binary_exponents_;
	options.digit_separators = digit_separators_;
	options.legacy_comment_bytes = hosted_ && system;
	options.lone_quotes = hosted_;
	options.gnu_escapes = hosted_;
	options.keyword_macros = hosted_;
	options.dollar_identifiers = hosted_ && !assembler_;
	options.crlf_splices = file->buffer().translation().c_line_endings || hosted_;
	if (options.c_source && report_splices_)
		options.spaced_splice_offsets = &frame->spaced_splices;
	frame->lexer.reset(new PPLexer(file->buffer(), options));
}

// All leading literal includes have run. Position the new primary's
// own lexer immediately after the last shared directive. Everything
// following it, including any additional directives, stays on the normal
// preprocessor path. In particular this does not synthesize an EOF token.
bool SourceStack::resume_primary(const std::string& path, const std::string& prefix)
{
    if (depth() != 2 || line_mode_ || frames_.front()->inclusion != 0 ||
        !files_.replace_primary(path, prefix)) return false;
    auto* frame = frames_.front().get();
    if (frame->file == files_.inclusion(0).file) return true;
    frame->file = files_.inclusion(0).file;
    start_lexer(frame, frame->file, false);
    for (;;)
    {
        const auto& token = frame->lexer->next();
        if (token.kind == PPTokenKind::EndOfFile || token.end > prefix.size()) return false;
        if (token.end == prefix.size()) return token.kind == PPTokenKind::NewLine;
    }
}

void SourceStack::mark_system_header(uint32_t location)
{
	SourceInclusion& inclusion = files_.inclusion_at(location);
	if (inclusion.parent == kNoInclusion)
		return;
	inclusion.system_from = std::min(inclusion.system_from, location);
	if (line_comments_)
		return;
	// Old ISO modes enable line comments for the rest of a system header.
	for (auto frame = frames_.rbegin(); frame != frames_.rend(); ++frame)
		if ((*frame)->base == inclusion.base)
		{
			(*frame)->lexer->allow_line_comments();
			return;
		}
}

// ---- ExpansionInput ------------------------------------------------------------------

const PPToken& SourceStack::next()
{
	if (has_peeked_)
	{
		has_peeked_ = false;
		token_ = peeked_;
		return token_;
	}
	if (line_mode_)
		lex_line(token_);
	else
		lex_text(token_);
	return token_;
}

const PPToken& SourceStack::next_header_operand()
{
	// A token already read as ordinary input keeps that interpretation.
	if (!has_peeked_ && (!line_mode_ || !line_ended_))
		request_header_name();
	return next();
}

const PPToken& SourceStack::peek()
{
	if (!has_peeked_)
	{
		if (line_mode_)
			lex_line(peeked_);
		else
			lex_text(peeked_);
		has_peeked_ = true;
	}
	return peeked_;
}

void SourceStack::lex_text(PPToken& token)
{
	if (text_state_ != TextState::Source)
	{
		if (text_state_ != TextState::Embed)
		{
			token = EndToken(directive_location_);
			return;
		}
		if (resource_->next(token))
		{
			++tokens_read_;
			trace.input(token.length);
			return;
		}
		resource_.reset();
		text_state_ = TextState::Source;
	}
	SourceFrame* frame = frames_.back().get();
	uint8_t flags = frame->at_line_start ? static_cast<uint8_t>(kStartOfLine | kLeadingSpace) : 0;
	for (;;)
	{
		// (The white space before the token, passed over at once.)
		const uint8_t space = keep_comments_ ? 0 : frame->lexer->skip_space();
		flags |= space;
		if ((space & kStartOfLine) != 0)
			frame->at_line_start = true;
		const PPToken& lexed = keep_comments_ ? frame->lexer->next_retaining_comments() : frame->lexer->next();
		switch (lexed.kind)
		{
		case PPTokenKind::WhitespaceSequence:
			flags |= kLeadingSpace;
			continue;
		case PPTokenKind::NewLine:
			flags |= kLeadingSpace | kStartOfLine;
			frame->at_line_start = true;
			continue;
		case PPTokenKind::EndOfFile:
			if (frames_.size() == 1)
			{
				text_state_ = TextState::End;
				directive_location_ = lexed.begin;
				token = EndToken(lexed.begin);
				return;
			}
			// An included file's text runs on into its includer's, which
			// continues at the start of the line after the #include.
			leave_file();
			frame = frames_.back().get();
			flags |= kLeadingSpace | kStartOfLine;
			continue;
		default:
			break;
		}
		frame->at_line_start = false;
		if ((flags & kStartOfLine) != 0 && lexed.punctuator == kHashPunctuator)
		{
			text_state_ = TextState::Directive;
			directive_location_ = lexed.begin;
			token = EndToken(lexed.begin);
			return;
		}
		// Text outside a guard's #ifndef group means the file has no guard.
		if (frame->guard_state != GuardState::Open)
			frame->guard_state = GuardState::None;
		token = lexed;
		token.flags = flags;
		stabilize(token, *frame);
		return;
	}
}

// ---- directive lines -------------------------------------------------------------------

const PPToken& SourceStack::next_in_line()
{
	read_line_token(token_);
	return token_;
}

void SourceStack::read_line_token(PPToken& token)
{
	SourceFrame* frame = frames_.back().get();
	uint8_t flags = 0;
	for (;;)
	{
		const PPToken& lexed = frame->lexer->next();
		if (lexed.kind == PPTokenKind::WhitespaceSequence)
		{
			flags |= kLeadingSpace;
			continue;
		}
		token = lexed;
		token.flags = flags;
		if (lexed.kind == PPTokenKind::NewLine || lexed.kind == PPTokenKind::EndOfFile)
		{
			frame->at_line_start = true;
			token.kind = PPTokenKind::NewLine;
			token.identifier = nullptr;
			token.hide_set = 0;
			return;
		}
		stabilize(token, *frame);
		return;
	}
}

void SourceStack::skip_line()
{
	if (line_mode_ && line_ended_)
		return;
	has_peeked_ = false;
	SourceFrame* frame = frames_.back().get();
	frame->lexer->skip_plain_line_rest();
	for (;;)
	{
		const PPTokenKind kind = frame->lexer->next().kind;
		if (kind == PPTokenKind::NewLine || kind == PPTokenKind::EndOfFile)
			break;
	}
	frame->at_line_start = true;
	line_ended_ = true;
}

void SourceStack::begin_line_input(const PPToken* first)
{
	line_mode_ = true;
	line_ended_ = false;
	has_peeked_ = first != nullptr;
	if (first != nullptr)
		peeked_ = *first;
}

void SourceStack::end_line_input()
{
	// Whatever the expansion left of the line is not part of the directive's
	// result, but the line still ends the directive.
	if (!line_ended_)
		skip_line();
	line_mode_ = false;
	has_peeked_ = false;
}

void SourceStack::lex_line(PPToken& token)
{
	if (line_ended_)
	{
		token = EndToken(directive_location_);
		return;
	}
	read_line_token(token);
	if (token.kind == PPTokenKind::NewLine)
	{
		line_ended_ = true;
		directive_location_ = token.begin;
		token = EndToken(token.begin);
	}
}

// ---- skipped groups -------------------------------------------------------------------

bool SourceStack::skip_to_directive()
{
	SourceFrame* frame = frames_.back().get();
	bool line_start = frame->at_line_start;
	for (;;)
	{
		if (line_start)
			frame->lexer->skip_plain_lines();
		const PPToken& lexed = frame->lexer->next();
		switch (lexed.kind)
		{
		case PPTokenKind::WhitespaceSequence:
			continue;
		case PPTokenKind::NewLine:
			line_start = true;
			continue;
		case PPTokenKind::EndOfFile:
			frame->at_line_start = true;
			return false;
		default:
			break;
		}
		if (line_start && lexed.punctuator == kHashPunctuator)
		{
			frame->at_line_start = false;
			directive_location_ = lexed.begin;
			return true;
		}
		line_start = false;
	}
}

// ---- tokens ----------------------------------------------------------------------------

void SourceStack::stabilize(PPToken& token, const SourceFrame& frame)
{
	++tokens_read_;
	trace.input(token.length);
	token.hide_set = 0;
	if (token.kind == PPTokenKind::Identifier)
	{
		token.identifier = identifiers_.intern(token.spelling, token.length);
		token.spelling = token.identifier->spelling;
		// The variadic names occur only in the replacement list of a variadic
		// macro ([cpp.replace] 16.3p5).
		if (VariadicMacroName(token.identifier) && !allow_va_args_)
			throw PreprocessError(token.begin,
				token.identifier == names_.va_args ? "__VA_ARGS__ outside a variadic macro's replacement list"
												   : "__VA_OPT__ outside a variadic macro's replacement list");
		return;
	}
	// A clean spelling is a view of the immutable source image; a translated
	// one lives in lexer scratch storage until the next token.
	const char* image = frame.file->buffer().data();
	if (__builtin_expect(token.spelling < image || token.spelling >= image + frame.file->buffer().size(), 0))
		token.spelling = arena_.copy_string(token.spelling, token.length);
}

void SourceStack::leave_file()
{
	observer_.leaving_file(*frames_.back());
	frames_.pop_back();
}
