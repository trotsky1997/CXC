#include <filesystem>
// Directive execution ([cpp] 16): conditional inclusion, macro definition,
// source file inclusion, line control, pragmas and errors.

#include "preprocess/preprocessor.h"
#include "preprocess/source/tu_dependency_facts.h"
#include "support/phase_clock.h"

#include <algorithm>
#include <cstring>
#include <iostream>

#include "lex/string_concatenation.h"
#include "lex/text_literal.h"

namespace {

// Nesting of included files beyond this is an error; recursive inclusion
// without a guard would otherwise not end.
const std::size_t kMaxIncludeDepth = 200;

// The largest line number #line may specify ([cpp.line] 16.4p3).
const uint64_t kMaxLineNumber = 2147483647;

bool IsPunctuatorToken(const PPToken& token, TokenKind kind)
{
	return token.kind == PPTokenKind::PreprocessingOpOrPunc && IsPunctuator(token.punctuator, kind);
}

bool IsElifMacro(IdentifierRole role)
{
	return role == IdentifierRole::Elifdef || role == IdentifierRole::Elifndef;
}

// The characters of an ordinary string literal without ud-suffix, decoded
// as phase 5 does; false for any other token.
bool DecodeOrdinaryString(const PPToken& token, std::string& text)
{
	TextLiteralParts parts;
	if (token.kind != PPTokenKind::StringLiteral || !SplitTextLiteral(token.spelling, token.length, parts) ||
		parts.prefix != EncodingPrefix::None || parts.raw)
	{
		return false;
	}
	StringLiteralSequence sequence;
	sequence.clear();
	sequence.add(token.spelling, token.length);
	if (!sequence.concatenate())
		return false;
	// The code units end with the terminating null.
	text.assign(reinterpret_cast<const char*>(sequence.data()), sequence.size() - 1);
	return true;
}

// `name` in `directory` (an -I directory, with or without its slash).
void join_path(std::string& path, const std::string& directory, const std::string& name)
{
	path.clear();
	path += directory;
	if (!directory.empty() && directory.back() != '/')
		path.push_back('/');
	path += name;
}

} // namespace

void Preprocessor::run_directive()
{
	++directives_;
	source_.begin_directive();
	const PPToken directive = source_.next_in_line();
	const IdentifierRole role = directive.kind == PPTokenKind::Identifier ? RoleOf(directive.identifier)
																		  : IdentifierRole::None;
	track_guard(role);
	// A `#` alone on its line is the null directive.
	if (directive.kind == PPTokenKind::NewLine)
		return;
	switch (role)
	{
	case IdentifierRole::If:
	case IdentifierRole::Ifdef:
	case IdentifierRole::Ifndef:
		run_conditional(role, directive);
		return;
	case IdentifierRole::Elif:
	case IdentifierRole::Elifdef:
	case IdentifierRole::Elifndef:
	case IdentifierRole::Else:
	case IdentifierRole::Endif:
		run_elif_else_endif(role, directive);
		return;
	case IdentifierRole::Include:
		run_include(directive, false);
		return;
	case IdentifierRole::Embed:
		run_embed(directive);
		return;
	case IdentifierRole::IncludeNext:
		if (!hosted_)
			throw PreprocessError(directive.begin, "invalid preprocessing directive");
		run_include(directive, true);
		return;
	case IdentifierRole::Warning:
		run_warning(directive);
		return;
	case IdentifierRole::Define:
		run_define(directive);
		return;
	case IdentifierRole::Undef:
		run_undef(directive);
		return;
	case IdentifierRole::Line:
		run_line(directive);
		return;
	case IdentifierRole::Error:
		run_error(directive);
	case IdentifierRole::Pragma:
		run_pragma_directive();
		return;
	default:
		if (assembler_)
		{
			source_.skip_line();
			return;
		}
		// A non-directive is an error in a group that is not skipped
		// (directives.md).
		throw PreprocessError(directive.begin, "invalid preprocessing directive");
	}
}

void Preprocessor::run_error(const PPToken& directive)
{
	const std::string message = diagnostic_directive_text("#error");
	throw PreprocessError(directive.begin, message.c_str());
}

void Preprocessor::run_warning(const PPToken& directive)
{
	if (modes_.language != 0 && modes_.language < 23)
	{
		if (!hosted_)
			throw PreprocessError(directive.begin, "invalid preprocessing directive");
		source_.skip_line();
		return;
	}
	if (modes_.language == 0 && !allow_c_extension(directive.begin, CEdition::C23, "#warning is a C23 extension"))
		throw PreprocessError(directive.begin, "#warning requires C23");
	if (suppress_warnings_)
	{
		source_.skip_line();
		return;
	}
	const std::string message = diagnostic_directive_text("#warning");
	if (warnings_as_errors_)
		throw PreprocessError(directive.begin, message.c_str());
	note_diagnostic(directive.begin,"preprocess","warning",message.c_str());
	std::cerr << describe(directive.begin, ("warning: " + message).c_str()) << '\n';
}

std::string Preprocessor::diagnostic_directive_text(const char* directive)
{
	std::string message = directive;
	const size_t prefix = message.size();
	for (const PPToken* token = &source_.next_in_line(); token->kind != PPTokenKind::NewLine;
		token = &source_.next_in_line())
	{
		if (message.size() == prefix || (token->flags & kLeadingSpace) != 0)
			message.push_back(' ');
		message.append(token->spelling, token->length);
	}
	return message;
}

// ---- conditional inclusion ----------------------------------------------------------------

void Preprocessor::run_conditional(IdentifierRole role, const PPToken& directive)
{
	bool taken;
	if (role == IdentifierRole::If)
	{
		taken = evaluate_condition(directive);
	}
	else
	{
		Identifier* name = conditional_macro(directive, "#ifdef and #ifndef require an identifier");
		taken = (name->macro != nullptr) == (role == IdentifierRole::Ifdef);
		// The first thing in the file: a whole-file guard if its #endif ends
		// the file.
		SourceFrame& frame = source_.current();
		if (role == IdentifierRole::Ifndef && frame.guard_state == GuardState::Start)
		{
			frame.guard_state = GuardState::Open;
			frame.guard = name;
			frame.guard_depth = conditionals_.size();
		}
	}
	conditionals_.push_back(Conditional{ directive.begin, taken, false });
	if (!taken)
		skip_group();
}

Identifier* Preprocessor::conditional_macro(const PPToken& directive, const char* message)
{
	const PPToken name = source_.next_in_line();
	if (name.kind != PPTokenKind::Identifier)
		throw PreprocessError(directive.begin, message);
	expect_end_of_directive(directive);
	return name.identifier;
}

void Preprocessor::check_elif_macro(IdentifierRole role, const PPToken& directive) const
{
	if (IsElifMacro(role) && modes_.language == 0 &&
		!allow_c_extension(directive.begin, CEdition::C23, "#elifdef and #elifndef are C23 extensions"))
		throw PreprocessError(directive.begin, "#elifdef and #elifndef require C23");
}

void Preprocessor::run_elif_else_endif(IdentifierRole role, const PPToken& directive)
{
	// This directive ends a group that was taken, so the rest of the section
	// is skipped; an #elif condition is not evaluated (16.1p6).
	Conditional& conditional = innermost_conditional(directive);
	check_elif_macro(role, directive);
	if (role == IdentifierRole::Endif)
	{
		expect_end_of_directive(directive);
		conditionals_.pop_back();
		return;
	}
	if (conditional.in_else)
		throw PreprocessError(directive.begin, "#elif or #else after #else");
	if (role == IdentifierRole::Else)
	{
		conditional.in_else = true;
		expect_end_of_directive(directive);
	}
	else
	{
		source_.skip_line();
	}
	skip_group();
}

Preprocessor::Conditional& Preprocessor::innermost_conditional(const PPToken& directive)
{
	// The section shall have begun in the same file.
	if (conditionals_.size() <= source_.current().conditional_depth)
		throw PreprocessError(directive.begin, "#elif, #else or #endif without #if");
	return conditionals_.back();
}

void Preprocessor::skip_group()
{
	// Only directive names are examined, to find the nested sections and the
	// directive that ends this group; their order is still checked
	// (directives.md).
	skipped_sections_.clear();
	for (;;)
	{
		if (!source_.skip_to_directive())
			throw PreprocessError(conditionals_.back().location, "unterminated conditional directive");
		++skipped_directives_;
		// Any token may follow `#` in a skipped group, __VA_ARGS__ included.
		source_.allow_va_args(true);
		const PPToken name = source_.next_in_line();
		source_.allow_va_args(false);
		if (name.kind == PPTokenKind::NewLine)
			continue;
		if (name.kind != PPTokenKind::Identifier)
		{
			source_.skip_line();
			continue;
		}
		if (skip_group_directive(name))
			return;
	}
}

bool Preprocessor::skip_group_directive(const PPToken& name)
{
	// Returns whether the skipped group ends here and a group is taken.
	SkippedSectionStack& nested = skipped_sections_;
	const IdentifierRole role = RoleOf(name.identifier);
	switch (role)
	{
	case IdentifierRole::If:
	case IdentifierRole::Ifdef:
	case IdentifierRole::Ifndef:
		nested.push_back(false);
		break;
	case IdentifierRole::Elif:
	case IdentifierRole::Elifdef:
	case IdentifierRole::Elifndef:
	case IdentifierRole::Else:
		if (nested.empty())
			break;
		if (nested.back())
			throw PreprocessError(name.begin, "#elif or #else after #else");
		nested.back() = role == IdentifierRole::Else;
		source_.skip_line();
		return false;
	case IdentifierRole::Endif:
		if (nested.empty())
			break;
		nested.pop_back();
		source_.skip_line();
		return false;
	case IdentifierRole::Include:
	case IdentifierRole::IncludeNext:
		// Keep `<...>` one token, as in a group that is not skipped.
		source_.request_header_name();
		source_.skip_line();
		return false;
	default:
		source_.skip_line();
		return false;
	}
	if (role == IdentifierRole::If || role == IdentifierRole::Ifdef || role == IdentifierRole::Ifndef)
	{
		source_.skip_line();
		return false;
	}

	// A directive of the section being skipped.
	track_guard(role);
	Conditional& conditional = conditionals_.back();
	check_elif_macro(role, name);
	if (role == IdentifierRole::Endif)
	{
		expect_end_of_directive(name);
		conditionals_.pop_back();
		return true;
	}
	if (conditional.in_else)
		throw PreprocessError(name.begin, "#elif or #else after #else");
	if (role == IdentifierRole::Else)
	{
		conditional.in_else = true;
		expect_end_of_directive(name);
	}
	else if (conditional.taken)
	{
		source_.skip_line();
		return false;
	}
	else if (IsElifMacro(role))
	{
		const Identifier* macro = conditional_macro(name, "#elifdef and #elifndef require an identifier");
		if ((macro->macro != nullptr) != (role == IdentifierRole::Elifdef))
			return false;
	}
	else if (!evaluate_condition(name))
	{
		return false;
	}
	if (conditional.taken)
		return false;
	conditional.taken = true;
	return true;
}

void Preprocessor::track_guard(IdentifierRole role)
{
	// Called for each directive of the file in groups that are not skipped,
	// and for the #elif, #else and #endif of a section being skipped.
	SourceFrame& frame = source_.current();
	switch (frame.guard_state)
	{
	case GuardState::Start:
		// An #ifndef is examined by run_conditional.
		if (role != IdentifierRole::Ifndef)
			frame.guard_state = GuardState::None;
		return;
	case GuardState::Open:
		if (conditionals_.size() == frame.guard_depth + 1)
		{
			if (role == IdentifierRole::Endif)
				frame.guard_state = GuardState::Closed;
			else if (role == IdentifierRole::Elif || IsElifMacro(role) || role == IdentifierRole::Else)
				frame.guard_state = GuardState::None;
		}
		return;
	case GuardState::Closed:
		frame.guard_state = GuardState::None;
		return;
	case GuardState::None:
		return;
	}
}

bool Preprocessor::evaluate_condition(const PPToken& directive)
{
	// The rest of the line is macro-replaced, `defined` and
	// __has_cpp_attribute are evaluated, and the PA3 evaluator computes the
	// value ([cpp.cond] 16.1p4).
	class ReplacedLine final : public PPTokenCursor
	{
	public:
		ReplacedLine(MacroExpander& expander, const SourcePositions& positions)
			: expander_(expander), positions_(positions), end_(PPToken())
		{}
		const PPToken& next() override
		{
			const PPToken& token = expander_.next();
			if (token.kind != PPTokenKind::EndOfFile)
			{
				if ((token.spelling_flags & kC23LiteralUcn) != 0)
					positions_.diagnose_c23_literal_ucn(token.begin);
				return token;
			}
			end_.kind = PPTokenKind::NewLine;
			end_.spelling = "";
			return end_;
		}

	private:
		MacroExpander& expander_;
		const SourcePositions& positions_;
		PPToken end_;
	};

	source_.begin_line_input(nullptr);
	directive_expander_->set_controlling_expression(true);
	ReplacedLine line(*directive_expander_, *this);
	const ControllingExpressionResult result = evaluator_.evaluate(line);
	directive_expander_->set_controlling_expression(false);
	source_.end_line_input();
	if (result.status == ControllingExpressionStatus::Empty)
		throw PreprocessError(directive.begin, "missing controlling expression");
	if (result.status == ControllingExpressionStatus::Invalid)
		throw PreprocessError(directive.begin, "invalid controlling expression");
	return result.value.bits != 0;
}

void Preprocessor::expect_end_of_directive(const PPToken& directive)
{
	if (source_.next_in_line().kind != PPTokenKind::NewLine)
		throw PreprocessError(directive.begin, "extra tokens at the end of the directive");
}

// ---- macro definition --------------------------------------------------------------------

Identifier* Preprocessor::read_macro_name(const PPToken& directive)
{
	const PPToken name = source_.next_in_line();
	if (name.kind != PPTokenKind::Identifier)
		throw PreprocessError(directive.begin, "a macro name must be an identifier");
	// Defining or undefining `defined` or a predefined macro name has
	// undefined behavior ([cpp.predefined] 16.8p4), diagnosed here; the
	// predefined definitions themselves are read first.
	const IdentifierRole role = RoleOf(name.identifier);
	if (role == IdentifierRole::Defined ||
		(role == IdentifierRole::ReservedMacroName && source_.current().file != predefined_))
		throw PreprocessError(name.begin, "this name cannot be defined or undefined");
	return name.identifier;
}

void Preprocessor::run_define(const PPToken& directive)
{
	Identifier* identifier = read_macro_name(directive);
	PPToken name = PPToken();
	name.kind = PPTokenKind::Identifier;
	name.identifier = identifier;
	name.spelling = identifier->spelling;
	name.length = identifier->length;
	name.begin = directive.begin;
	if (modes_.language == 0 && extension_warnings_ != ExtensionWarnings::Disabled && !warn_system_headers_ &&
		in_system_header(directive.begin))
		name.flags |= kQuietSystemMacro;
	LineTokens tokens(*this);
	MacroDefinition* macro = definition_parser_.parse(tokens, name);
	// A macro may be redefined only identically (16.3p2); a command-line
	// definition or a host compiler's predefined one yields to a later one,
	// the command line's or the source's (as the host compilers do).
	if (identifier->macro != nullptr)
	{
		const uint32_t defined_at = identifier->macro->location;
		if ((defined_at >= command_line_begin_ && defined_at < command_line_end_) ||
			(defined_at >= host_predefines_begin_ && defined_at < host_predefines_end_))
		{
			bind_macro(identifier, macro);
			return;
		}
		if (!definition_parser_.same_definition(*identifier->macro, *macro))
		{
			// GNU system headers may replace a source's fallback definition;
			// their macro-redefinition diagnostic is suppressed. Keep the
			// ordinary source and non-hosted rules strict (16.3p2).
			if (!hosted_ || !in_system_header(directive.begin))
				throw PreprocessError(directive.begin, "macro redefined differently");
			bind_macro(identifier, macro);
		}
		return;
	}
	bind_macro(identifier, macro);
}

void Preprocessor::run_undef(const PPToken& directive)
{
	Identifier* identifier = read_macro_name(directive);
	expect_end_of_directive(directive);
	bind_macro(identifier, nullptr);
}

void Preprocessor::bind_macro(Identifier* name, MacroDefinition* definition)
{
	if (name->macro == definition)
		return;
	name->macro = definition;
	++macro_state_.binding_revision;
}

// ---- source file inclusion -----------------------------------------------------------------

void Preprocessor::run_include(const PPToken& directive, bool next)
{
	// `#include <h-chars>` or `"q-chars"`, or other tokens that macro
	// replacement turns into a string literal or `< ... >` ([cpp.include]
	// 16.2p2-p4).
	source_.request_header_name();
	const PPToken first = source_.next_in_line();
	std::string name;
	bool angle = false;
	if (first.kind == PPTokenKind::HeaderName)
	{
		// A header-name is already one token. Remaining tokens can be
		// macro-replaced, including when they all expand to nothing.
		const PPToken after = source_.next_in_line();
		if (after.kind != PPTokenKind::NewLine)
		{
			source_.begin_line_input(&after);
			read_replaced_line(line_tokens_);
			source_.end_line_input();
			if (!line_tokens_.empty())
				throw PreprocessError(directive.begin, "extra tokens at the end of the directive");
		}
		name.assign(first.spelling + 1, first.length - 2);
		angle = first.spelling[0] == '<';
	}
	else if (first.kind == PPTokenKind::NewLine)
	{
		throw PreprocessError(directive.begin, "#include requires a file name");
	}
	else
	{
		name = read_replaced_include_name(directive, first, angle);
	}
	if (include_trace_)
		include_trace_->request(*this, directive.begin, "include", name, angle, next, first.kind != PPTokenKind::HeaderName);
	include_file(directive, name, angle, next);
}

std::string Preprocessor::read_replaced_include_name(const PPToken& directive, const PPToken& first, bool& angle)
{
	source_.begin_line_input(&first);
	read_replaced_line(line_tokens_);
	source_.end_line_input();

	std::string name;
	const bool raw_header_spelling = hosted_ || modes_.language == 0;
	if (line_tokens_.size() == 1)
	{
		const PPToken& token = line_tokens_.front();
		if (raw_header_spelling)
		{
			if (token.kind == PPTokenKind::StringLiteral && token.length > 2 && token.spelling[0] == '"')
				return std::string(token.spelling + 1, token.length - 2);
		}
		else if (DecodeOrdinaryString(token, name))
		{
			return name;
		}
	}
	// The spellings between `<` and `>` form the name, with a space for each
	// white-space separation (the implementation-defined combination of
	// 16.2p4). C retains a space after `<` and drops one before `>`.
	if (line_tokens_.size() >= 3 && IsPunctuatorToken(line_tokens_.front(), TokenKind::OP_LT) &&
		IsPunctuatorToken(line_tokens_.back(), TokenKind::OP_GT))
	{
		for (std::size_t i = 1; i + 1 < line_tokens_.size(); ++i)
		{
			if ((modes_.language == 0 || i != 1) && (line_tokens_[i].flags & kLeadingSpace) != 0)
				name.push_back(' ');
			name.append(line_tokens_[i].spelling, line_tokens_[i].length);
		}
		if (name.find('>') == std::string::npos)
		{
			angle = true;
			return name;
		}
	}
	throw PreprocessError(directive.begin, "#include requires a header name or string literal");
}

SourceFile* Preprocessor::open_include_candidate(const std::string& path, const char* group, int32_t index)
{
    auto* phases=dependency_facts_?dependency_facts_->phases:nullptr;
    cxc::support::ScopedPhase timing(phases?&phases->lookup:nullptr);
    auto open=[&]()->SourceFile* {
    if(native_sdk_root_.empty()) return files_.open(path);
    // SDK files are supplied only from the pinned exact declared physical
    // header images. Never resolve an unlisted descendant or escape from a
    // SDK search path. Explicit project input paths remain normal includes.
    const auto inside = [&](const std::string& p) {
        const auto n = native_sdk_root_.size();
        return p.size() >= n && (p.size() == n || p[n] == '/') && p.compare(0, n, native_sdk_root_) == 0;
    };
    const bool pinned = inside(path);
    if (!NativeTuDependencyFacts::direct_absolute_path(path)) {
        std::error_code error;
        const auto normalized = std::filesystem::absolute(std::filesystem::path(path), error)
                                    .lexically_normal().generic_string();
        // Reject a noncanonical spelling inside the SDK in either direction.
        if ((pinned && (error || path != normalized)) || (!pinned && !error && inside(normalized)))
            return nullptr;
    }
    if (pinned) {
        // The selected string equality compares common prefixes even for
        // different lengths. SDK paths share long directory prefixes.
        const auto size = path.size();
        for (const auto& header : native_sdk_headers_)
            if (header.path.size() == size && header.path == path)
                return files_.add_pinned_file(path, header.text, header.identity);
        return nullptr;
    }
    return files_.open(path);
    };
    const bool cached = include_trace_ && files_.cached_path(path);
    auto* result=open();
    if(dependency_facts_)dependency_facts_->probe(path,result!=nullptr);
    if (include_trace_)
        include_trace_->candidate(*this, path, group, index, result != nullptr, cached, result);
    return result;
}

SourceFile* Preprocessor::find_include(
	const std::string& name, bool angle, bool next, std::string& path, int32_t& index)
{
	index = -1;
	const size_t start = angle ? angle_paths_ : 0;
	const auto search = [&](size_t first) -> SourceFile* {
		for (size_t i = first; i < include_paths_.size(); ++i)
		{
			join_path(path, include_paths_[i], name);
			if (SourceFile* match = open_include_candidate(path, "search", static_cast<int32_t>(i)))
			{
				index = static_cast<int32_t>(i);
				return match;
			}
		}
		return nullptr;
	};
	if (next)
	{
		const int32_t found_in = source_.current().search_index;
		return search(found_in < 0 ? start : static_cast<size_t>(found_in) + 1);
	}
	const bool physical_search = hosted_ || modes_.language == 0;
	if (physical_search && !name.empty() && name.front() == '/')
		return open_include_candidate(path = name, "absolute");
	if (angle)
	{
		SourceFile* match = search(start);
		if (match != nullptr || physical_search)
			return match;
	}

	// The course profile uses the presumed filename and falls back
	// to the working directory. The C profile uses the path that named
	// this inclusion and searches the configured quote and angle paths.
	const SourceInclusion& inclusion = source_.current_inclusion();
	const std::string& current = physical_search ? inclusion.entry_name() : inclusion.presumed_name;
	const std::size_t slash = current.rfind('/');
	path.assign(current, 0, slash == std::string::npos ? 0 : slash + 1);
	path.append(name);
	if (SourceFile* match = open_include_candidate(path, "relative"))
		return match;
	if (!angle)
		if (SourceFile* match = search(start))
			return match;
	return physical_search || slash == std::string::npos ? nullptr : open_include_candidate(path = name, "working");
}

bool Preprocessor::can_include(const std::string& name, bool angle, bool next, uint32_t at, bool expanded)
{
	std::string path;
	int32_t index;
	if (include_trace_)
		include_trace_->request(*this, at, "has-include", name, angle, next, expanded);
	SourceFile* file = find_include(name, angle, next, path, index);
	if (include_trace_)
		include_trace_->result(*this, file ? "present" : "absent", path, file);
	if (file == nullptr)
		return false;
	// A successful existence probe can select a different preprocessing or
	// named-module branch even without entering the file. Record the real
	// selected resource, using the same side-dependency list as #embed.
	const bool system = source_.current_inclusion().is_system(source_.directive_location()) ||
		(index >= 0 && static_cast<size_t>(index) >= system_paths_);
	embed_dependencies_.emplace_back(std::move(path), system);
	return true;
}

void Preprocessor::include_file(const PPToken& directive, const std::string& name, bool angle, bool next)
{
	// The path found becomes the new __FILE__.
	std::string path;
	int32_t index;
	SourceFile* file = find_include(name, angle, next, path, index);
	if (!file && include_trace_)
		include_trace_->result(*this, "missing", path, file);
	if (file == nullptr && angle && !missing_headers_note_.empty())
		throw PreprocessError(directive.begin, ("include file not found\n" + missing_headers_note_).c_str());
	if (file == nullptr)
		throw PreprocessError(directive.begin, "include file not found");
	if (once_files_.count(file->identity()) != 0)
	{
		if (include_trace_)
			include_trace_->result(*this, "once", path, file);
		return;
	}
	// Its guard is defined, so the whole file would be skipped.
	if (file->guard() != nullptr && file->guard()->macro != nullptr)
	{
		++guarded_skips_;
		if (include_trace_)
			include_trace_->result(*this, "guard", path, file);
		return;
	}
	if (source_.depth() > kMaxIncludeDepth)
	{
		if (include_trace_)
			include_trace_->result(*this, "depth-limit", path, file);
		throw PreprocessError(directive.begin, "#include nested too deeply");
	}
	++includes_;
	const bool system = source_.current_inclusion().is_system(directive.begin) ||
		(index >= 0 && static_cast<size_t>(index) >= system_paths_);
	source_.enter(file, path, conditionals_.size(), index, directive.begin, system);
	if (include_trace_)
		include_trace_->result(*this, "entered", path, file, system);
	if (ignored_extension_groups_ != 0)
	{
		source_.current().extension_warnings_on_entry = ignored_extension_groups_;
		extension_group_changes_[source_.current().base] = ignored_extension_groups_;
	}
}

// ---- line control, pragmas ---------------------------------------------------------------------

void Preprocessor::run_line(const PPToken& directive)
{
	// After macro replacement: digit-sequence, optionally followed by an
	// ordinary string literal ([cpp.line] 16.4p3-p5).
	source_.begin_line_input(nullptr);
	read_replaced_line(line_tokens_);
	source_.end_line_input();
	const uint32_t new_line = source_.directive_location();

	if (line_tokens_.empty() || line_tokens_.size() > 2 || line_tokens_[0].kind != PPTokenKind::PPNumber)
		throw PreprocessError(directive.begin, "#line requires a line number");
	const PPToken& digits = line_tokens_[0];
	const bool c23_separators = modes_.language == 0 && modes_.c_edition >= CEdition::C23;
	uint64_t number = 0;
	for (uint32_t i = 0; i < digits.length; ++i)
	{
		const char c = digits.spelling[i];
		if (c23_separators && c == '\'' && i != 0 && i + 1 < digits.length && digits.spelling[i - 1] >= '0' &&
			digits.spelling[i - 1] <= '9' && digits.spelling[i + 1] >= '0' && digits.spelling[i + 1] <= '9')
			continue;
		if (c < '0' || c > '9')
			throw PreprocessError(directive.begin, "#line requires a digit sequence");
		number = number * 10 + static_cast<uint64_t>(c - '0');
		if (number > kMaxLineNumber)
			throw PreprocessError(directive.begin, "#line number out of range");
	}
	if (number == 0)
		throw PreprocessError(directive.begin, "#line number out of range");
	std::string name;
	if (line_tokens_.size() == 2 && !DecodeOrdinaryString(line_tokens_[1], name))
		throw PreprocessError(directive.begin, "#line requires an ordinary string literal");

	// The source line after the directive has the given number.
	SourceInclusion& inclusion = source_.current_inclusion();
	const int64_t next_physical = inclusion.file->physical_line(new_line - inclusion.base) + 1;
	inclusion.earlier.push_back(SourceLineState{ new_line, inclusion.line_delta, inclusion.presumed_name });
	inclusion.line_delta = static_cast<int64_t>(number) - next_physical;
	if (line_tokens_.size() == 2)
	{
		inclusion.presumed_name = name;
		inclusion.file_literal = nullptr;
	}
}

namespace {

bool PragmaWord(const PPToken& token, const char* word)
{
	const size_t length = std::strlen(word);
	return token.kind == PPTokenKind::Identifier && token.length == length &&
		std::memcmp(token.spelling, word, length) == 0;
}

} // namespace

bool Preprocessor::language_pragma_family(const PPToken& token)
{
	return PragmaWord(token, "GCC") || PragmaWord(token, "clang");
}

void Preprocessor::run_language_pragma(uint32_t location)
{
	const PPToken name = source_.next_in_line();
	if (name.kind == PPTokenKind::NewLine)
		return;
	if (visibility_pragma_name(name))
	{
		PPToken operands[5];
		unsigned count = 0;
		for (; count < 5; ++count)
		{
			operands[count] = source_.next_in_line();
			if (operands[count].kind == PPTokenKind::NewLine || operands[count].kind == PPTokenKind::EndOfFile)
				break;
		}
		if (count == 5)
			source_.skip_line();
		apply_visibility_pragma(operands, count);
		return;
	}
	const PPToken action = source_.next_in_line();
	if (action.kind == PPTokenKind::NewLine)
	{
		apply_language_pragma(location, name, action, action);
		return;
	}
	const PPToken warning = source_.next_in_line();
	apply_language_pragma(location, name, action, warning);
	if (warning.kind != PPTokenKind::NewLine)
		source_.skip_line();
}

bool Preprocessor::visibility_pragma_name(const PPToken& token)
{
	return PragmaWord(token, "visibility");
}

void Preprocessor::apply_visibility_pragma(const PPToken* operands, unsigned count)
{
	if (count == 1 && PragmaWord(operands[0], "pop") && !visibility_pragma_stack_.empty())
	{
		visibility_pragma_ = visibility_pragma_stack_.back();
		visibility_pragma_stack_.pop_back();
	}
	else if (count == 4 && PragmaWord(operands[0], "push") && IsPunctuatorToken(operands[1], TokenKind::OP_LPAREN) &&
		operands[2].kind == PPTokenKind::Identifier && IsPunctuatorToken(operands[3], TokenKind::OP_RPAREN))
	{
		ir_model::SymbolVisibility value;
		if (!ir_model::source_visibility(operands[2].spelling, operands[2].length, &value))
			return;
		visibility_pragma_stack_.push_back(visibility_pragma_);
		visibility_pragma_.specified = true;
		visibility_pragma_.value = value;
	}
	else
		return;
	if (visibility_pragma_observer_ != nullptr)
		visibility_pragma_observer_(visibility_pragma_context_, visibility_pragma_);
}

void Preprocessor::apply_language_pragma(
	uint32_t location, const PPToken& name, const PPToken& action, const PPToken& warning)
{
	if (PragmaWord(name, "system_header"))
	{
		source_.mark_system_header(location);
		return;
	}
	if (extension_warnings_ == ExtensionWarnings::Disabled || !PragmaWord(name, "diagnostic"))
		return;

	const uint8_t previous = ignored_extension_groups_;
	if (PragmaWord(action, "push"))
		saved_extension_groups_.push_back(previous);
	else if (PragmaWord(action, "pop") && !saved_extension_groups_.empty())
	{
		ignored_extension_groups_ = saved_extension_groups_.back();
		saved_extension_groups_.pop_back();
	}
	else if (PragmaWord(action, "ignored"))
	{
		std::string option;
		if (DecodeOrdinaryString(warning, option))
		{
			if (option == "-Wc++14-extensions")
				ignored_extension_groups_ |= extension_group(14);
			else if (option == "-Wc++17-extensions")
				ignored_extension_groups_ |= extension_group(17);
			else if (option == "-Wc++20-extensions")
				ignored_extension_groups_ |= extension_group(20);
			else if (option == "-Wc++23-extensions")
				ignored_extension_groups_ |= extension_group(23);
		}
	}
	if (ignored_extension_groups_ != previous)
		extension_group_changes_[location] = ignored_extension_groups_;
}

bool Preprocessor::c_stdc_pragma(const PPToken& token) const
{
	return identifiers_.language() == SourceLanguage::C && PragmaWord(token, "STDC");
}

CFloatPragma Preprocessor::c_float_pragma(const PPToken& token)
{
	if (PragmaWord(token, "FENV_ACCESS"))
		return CFloatPragma::FenvAccess;
	if (PragmaWord(token, "FP_CONTRACT"))
		return CFloatPragma::FpContract;
	if (PragmaWord(token, "CX_LIMITED_RANGE"))
		return CFloatPragma::CxLimitedRange;
	return CFloatPragma::None;
}

void Preprocessor::apply_c_float_pragma(CFloatPragma pragma, const PPToken& mode, bool complete, uint32_t location)
{
	CPragmaSetting setting = CPragmaSetting::Unspecified;
	if (PragmaWord(mode, "ON"))
		setting = CPragmaSetting::On;
	else if (PragmaWord(mode, "OFF"))
		setting = CPragmaSetting::Off;
	else if (PragmaWord(mode, "DEFAULT"))
		setting = CPragmaSetting::Default;
	if (!complete || setting == CPragmaSetting::Unspecified)
		throw PreprocessError(location,
			pragma == CFloatPragma::FenvAccess       ? "expected ON, OFF, or DEFAULT after STDC FENV_ACCESS"
				: pragma == CFloatPragma::FpContract ? "expected ON, OFF, or DEFAULT after STDC FP_CONTRACT"
													 : "expected ON, OFF, or DEFAULT after STDC CX_LIMITED_RANGE");
	if (float_pragma_observer_ != nullptr)
		float_pragma_observer_(float_pragma_context_, pragma, setting);
}

void Preprocessor::run_pragma_directive()
{
	const PPToken& first = source_.next_in_line();
	if (first.kind == PPTokenKind::NewLine)
		return;
	if (first.kind == PPTokenKind::Identifier && RoleOf(first.identifier) == IdentifierRole::Once)
		mark_once();
	else if (first.kind == PPTokenKind::Identifier && first.length == 4 && std::memcmp(first.spelling, "pack", 4) == 0)
	{
		run_pack_pragma(first);
		return;
	}
	else if (c_stdc_pragma(first))
	{
		const uint32_t location = first.begin;
		const PPToken name = source_.next_in_line();
		if (name.kind == PPTokenKind::NewLine)
			return;
		const CFloatPragma pragma = c_float_pragma(name);
		if (pragma != CFloatPragma::None)
		{
			const PPToken mode = source_.next_in_line();
			const bool complete = mode.kind == PPTokenKind::NewLine ||
				source_.next_in_line().kind == PPTokenKind::NewLine;
			apply_c_float_pragma(pragma, mode, complete, location);
			return;
		}
	}
	else if (language_pragma_family(first))
	{
		run_language_pragma(first.begin);
		return;
	}
	else
	{
		const MacroPragma pragma = macro_pragma(first);
		if (pragma != MacroPragma::None)
		{
			run_macro_pragma(pragma);
			return;
		}
	}
	source_.skip_line();
}

Preprocessor::MacroPragma Preprocessor::macro_pragma(const PPToken& token)
{
	if (token.kind == PPTokenKind::Identifier)
	{
		if (token.length == 10 && std::memcmp(token.spelling, "push_macro", 10) == 0)
			return MacroPragma::Push;
		if (token.length == 9 && std::memcmp(token.spelling, "pop_macro", 9) == 0)
			return MacroPragma::Pop;
	}
	return MacroPragma::None;
}

void Preprocessor::run_macro_pragma(MacroPragma pragma)
{
	PPToken operands[3];
	for (PPToken& operand : operands)
	{
		operand = source_.next_in_line();
		if (operand.kind == PPTokenKind::NewLine)
			return;
	}
	apply_macro_pragma(pragma, operands[0], operands[1], operands[2]);
	source_.skip_line();
}

void Preprocessor::apply_macro_pragma(
	MacroPragma pragma, const PPToken& open, const PPToken& name, const PPToken& close)
{
	if (!IsPunctuatorToken(open, TokenKind::OP_LPAREN) || name.kind != PPTokenKind::StringLiteral ||
		!IsPunctuatorToken(close, TokenKind::OP_RPAREN))
		return;
	TextLiteralParts parts;
	if (!SplitTextLiteral(name.spelling, name.length, parts) || parts.prefix != EncodingPrefix::None || parts.raw ||
		parts.suffix_begin != name.length || parts.body_begin == parts.body_end)
		return;
	Identifier* identifier = identifiers_.intern(name.spelling + parts.body_begin, parts.body_end - parts.body_begin);
	SavedMacro** top = saved_macros_.find(identifier->id);
	if (pragma == MacroPragma::Push)
	{
		SavedMacro* saved = free_saved_macros_;
		if (saved != nullptr)
			free_saved_macros_ = saved->next;
		else
			saved = arena_.allocate_array<SavedMacro>(1);
		*saved = SavedMacro{ identifier->macro, top != nullptr ? *top : nullptr };
		if (top != nullptr)
			*top = saved;
		else
			saved_macros_.insert(identifier->id, saved);
	}
	else if (top != nullptr && *top != nullptr)
	{
		SavedMacro* saved = *top;
		bind_macro(identifier, saved->binding);
		*top = saved->next;
		saved->next = free_saved_macros_;
		free_saved_macros_ = saved;
	}
}

void Preprocessor::run_pack_pragma(const PPToken& directive)
{
	(void)directive;
	std::vector<PPToken> operands;
	for (;;)
	{
		const PPToken& token = source_.next_in_line();
		if (token.kind == PPTokenKind::NewLine || token.kind == PPTokenKind::EndOfFile)
			break;
		operands.push_back(token);
	}
	apply_pack_pragma(operands);
}

void Preprocessor::apply_pack_pragma(const std::vector<PPToken>& operands)
{
	// The GCC/MSVC `#pragma pack(n)`, `pack(push[, n])`, `pack(pop)` and
	// `pack()` (or the same through _Pragma): the maximum member alignment
	// of the classes defined later; `pack(show)` only reports it (an
	// ill-formed one is ignored, [cpp.pragma] 16.6).
	bool push = false, pop = false, has_value = false;
	uint32_t value = 0;
	for (const PPToken& token : operands)
	{
		if (token.kind == PPTokenKind::Identifier && token.length == 4 && std::memcmp(token.spelling, "push", 4) == 0)
			push = true;
		else if (token.kind == PPTokenKind::Identifier && token.length == 3 &&
			std::memcmp(token.spelling, "pop", 3) == 0)
			pop = true;
		else if (token.kind == PPTokenKind::Identifier && token.length == 4 &&
			std::memcmp(token.spelling, "show", 4) == 0)
			return;
		else if (token.kind == PPTokenKind::PPNumber)
		{
			value = 0;
			for (uint32_t i = 0; i < token.length && token.spelling[i] >= '0' && token.spelling[i] <= '9'; ++i)
				value = value * 10 + static_cast<uint32_t>(token.spelling[i] - '0');
			has_value = true;
		}
	}
	if (push)
		pack_stack_.push_back(pack_);
	if (pop)
	{
		if (!pack_stack_.empty())
		{
			pack_ = pack_stack_.back();
			pack_stack_.pop_back();
		}
		if (!has_value)
			return;
	}
	if (has_value && value != 0 && (value & (value - 1)) != 0)
		return;
	if (has_value || (!push && !pop))
		pack_ = value;
}

bool Preprocessor::continue_macro_arguments()
{
	if (!hosted_ || !source_.at_directive())
		return false;
	// The text expander is still collecting raw arguments. A directive's
	// controlling expression or computed include needs independent rescan
	// contexts, with the same definitions and translation-unit state.
	MacroExpander directive(arena_, identifiers_, names_, *this, macro_state_);
	directive.set_input(&source_);
	directive.set_binary_exponents(source_.binary_exponents());
	directive.set_digit_separators(source_.digit_separators());
	directive.set_c_edition(modes_.c_edition);
	directive.set_hosted_recursion(hosted_);
	struct Restore
	{
		MacroExpander*& slot;
		MacroExpander* previous;
		~Restore() { slot = previous; }
	} restore{ directive_expander_, directive_expander_ };
	directive_expander_ = &directive;
	run_directive();
	return true;
}

void Preprocessor::read_replaced_line(std::vector<PPToken>& tokens)
{
	tokens.clear();
	for (;;)
	{
		const PPToken& token = directive_expander_->next();
		if (token.kind == PPTokenKind::EndOfFile)
			return;
		tokens.push_back(token);
	}
}
