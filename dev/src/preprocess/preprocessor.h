#pragma once

#include <cstdint>
#include <functional>
#include <iosfwd>
#include <map>
#include <string>
#include <unordered_set>
#include <vector>
#include "gpu_compile/stages.hpp"

#include "lex/identifier_table.h"
#include "lex/source_language.h"
#include "preprocess/c_float_pragmas.h"
#include "preprocess/visibility_pragma.h"
#include "preprocess/expr/controlling_expression.h"
#include "preprocess/macro/feature_probes.h"
#include "preprocess/macro/macro_definition.h"
#include "preprocess/macro/macro_expander.h"
#include "preprocess/preprocess_error.h"
#include "preprocess/preprocessor_names.h"
#include "preprocess/skipped_section_stack.h"
#include "preprocess/source/source_files.h"
#include "preprocess/source/source_stack.h"
#include "preprocess/tokens/pp_token_cursor.h"
#include "support/flat_map.h"
#include "support/memory/arena.h"
#include "support/telemetry.h"
#include "target_model.h"

namespace driver {class NativeCpp2SourceMap;}
class NativeIncludeTrace;

enum class ExtensionWarnings : uint8_t
{
	Disabled,
	Pedantic,
	Errors
};

enum class SourceOption : uint8_t
{
	Default,
	Enabled,
	Disabled
};

struct SourceLexOptions
{
	cxc::gpu_compile::Device compile_device = cxc::gpu_compile::Device::cpu;
	SourceOption trigraphs = SourceOption::Default;
	SourceOption splice_errors = SourceOption::Default;
	bool warnings_as_errors = false;
	bool suppress_warnings = false;
	bool warn_spaced_splices = true;
};

// Values of the predefined macros that come from outside the translation
// unit ([cpp.predefined] 16.8, directives.md).
struct PinnedSdkHeader {
    std::string path,text;
    FileIdentity identity;
};

struct PreprocessorOptions
{
	SourceLanguage language = SourceLanguage::Cxx;
	target_model::Target target = target_model::Target::Linux;
	bool c_freestanding = false;
    // Explicit selected Native C++ freestanding header environment; independent of hosted parser extension support.
    bool cxx_freestanding = false;
    // The complete compiler dialect includes inline variables, constexpr
    // static members, builtin syntax and modern template deduction. Those
    // language rules also apply with no hosted headers or runtime.
    bool driver_language() const { return hosted || cxx_freestanding; }
	bool c_contract_by_default = false;
	bool atomics_enabled = true;
	// __CPPGM_AUTHOR__'s string contents.
	std::string author;
	// __DATE__ ("Mmm dd yyyy") and __TIME__ ("hh:mm:ss") contents, taken
	// once per process.
	std::string date;
	std::string time;
	// Directories searched for an included file after the including file's
	// directory and before the working directory (-I, in order).
	std::vector<std::string> include_paths;
	// Directories searched only for quoted includes, before the -I chain.
	std::vector<std::string> quote_include_paths;
	// Resource search directories for C23 #embed and __has_embed.
	std::vector<std::string> embed_paths;
	// Hosted mode (cppgm's -E, -c and link modes, PA26/PA30): the system
	// directories searched after include_paths by both #include forms
	// (-isystem, then the host's standard directories unless -nostdinc),
	// the host compiler's predefined macros and builtin declarations (text
	// read after this implementation's own predefined macros), the GNU and
	// Clang probes (macro/macro_definition.h), answered for `modes`, and
	// the directives #include_next and #warning.
	bool hosted = false;
	// GNU assembler-with-cpp: unknown hash directives are assembly comments.
	bool assembler = false;
	bool keep_comments = false;
	// The literal forms read (see ClassifyNumber): the compiler's GCC
	// dialect, or C++11's alone (the standalone PA2-PA4 tools).
	NumberDialect literals = NumberDialect::Cxx11;
	// The target's plain-char representation (-funsigned-char); distinct
	// from the explicitly signed and unsigned character types.
	bool plain_char_unsigned = false;
	bool short_wchar = false;
	bool ms_anonymous_structs = false;
	bool sse = true;
	bool sse2 = true;
	bool popcnt = false;   // explicit -mpopcnt target capability
	uint8_t sse_level = 0; // beyond SSE2: SSE3, SSSE3, SSE4.1, SSE4.2
	std::vector<std::string> system_include_paths;
    std::string native_sdk_root;
    std::vector<PinnedSdkHeader> native_sdk_headers;
	// Lines that follow the error of an `#include <...>` that finds no file,
	// when the standard directories are not on this system; else empty.
	std::string missing_headers_note;
	std::string host_predefines;
	// The builtin declarations a hosted translation unit is compiled with
	// (`__builtin_va_list` ...), source text read after the predefined
	// macros: part of what is compiled, not of what -E writes.
	std::string builtin_declarations;
	FeatureModes modes;
	// The decoded language edition used by the frontend, or zero for C.
	uint8_t cxx_edition = 11;
	CEdition c_edition = CEdition::C17;
	// The strict ISO dialect (-std=c++11, c++14, c++17): the host's
	// predefined macros for it (__STRICT_ANSI__) instead of the GNU
	// dialect's (gnu++11 ..., and the default).
	bool strict = false;
	ExtensionWarnings extension_warnings = ExtensionWarnings::Disabled;
	bool warn_system_headers = false;
	SourceLexOptions source_lex;
	bool diagnose_cxx_extensions() const { return strict || extension_warnings != ExtensionWarnings::Disabled; }
	bool gnu_c() const { return language == SourceLanguage::C && !strict; }
	bool iso_c_before_c99() const { return language == SourceLanguage::C && strict && c_edition < CEdition::C99; }
	bool diagnose_pre_c23_binary_literals() const
	{
		return language == SourceLanguage::C && c_edition < CEdition::C23 &&
			extension_warnings != ExtensionWarnings::Disabled;
	}
	// -D and -U as #define and #undef lines, then each -include file as an
	// #include "file" line, read after the predefined macros; a source
	// #define may replace their definitions.
	std::string command_line;
};

// A source-manager-owned physical identifier image. Offsets are byte offsets
// in file, with an exclusive end; a translation-unit location is not an offset.
struct WrittenIdentifierRange
{
	std::string file;
	uint64_t begin_byte = 0;
	uint64_t end_byte = 0;
    bool physical_identity=false;
    uint64_t device=0,inode=0;
};

// The presumed file name and line of a translation unit's location (16.4,
// 16.8), which later phases report (the source-location builtins).
class SourcePositions
{
public:
	virtual std::string file_of(uint32_t location) const = 0;
	virtual uint64_t line_of(uint32_t location) const = 0;
	// The 1-based byte column in its physical line.
	virtual uint64_t column_of(uint32_t location) const = 0;
	// Only succeeds for a directly written identifier whose original bytes are
	// still owned by the source manager. Unknown producers remain point-only.
	virtual bool written_identifier_range(uint32_t, const std::string&, WrittenIdentifierRange&) const
	{
		return false;
	}
	// Whether the location is in a system header.
	virtual bool in_system_header(uint32_t location) const = 0;
    // Only source managers with genuine retained location/token evidence
    // provide diagnostic extents. A point is never fabricated from a sentinel.
    virtual bool has_diagnostic_location(uint32_t) const { return false; }
    virtual bool diagnostic_token_end(uint32_t,uint32_t&) const { return false; }

	// Called only for recognized syntax that predates its introducing edition.
	virtual bool allow_cxx_extension(
		uint32_t location, uint8_t edition, const char* message, bool suppressible_in_headers = true) const = 0;
	virtual bool allow_c_extension(uint32_t location, CEdition edition, const char* message) const = 0;
	virtual bool allow_gnu_c_extension(uint32_t location, const char* message) const = 0;
	virtual void diagnose_c23_literal_ucn(uint32_t location) const = 0;
	virtual void diagnose_c23_binary_literal(const PPToken& token) const = 0;
	virtual void diagnose_c90_hex_float(uint32_t location) const = 0;

protected:
	~SourcePositions() {}
};

// Work counters of one translation unit (spec §9 telemetry).
struct PreprocessorCounters
{
	telemetry::Counter source_tokens;
	telemetry::Counter directives;
	telemetry::Counter skipped_directives;
	telemetry::Counter includes;
	telemetry::Counter guarded_skips;
	telemetry::Counter files;
	telemetry::Counter source_bytes;
	telemetry::Counter identifiers;
	telemetry::Counter arena_bytes;
	MacroExpansionCounters expansion;
};

// Translation phase 4 of one translation unit ([cpp] 16, preproc handout):
// a pull cursor of fully macro-replaced preprocessing tokens with the
// directives executed. White space is carried as token flags; identifiers
// are interned; every token's spelling stays valid for the translation unit.
// All preprocessing state (macros, conditionals, #pragma once files,
// __COUNTER__) belongs to this object, so each primary source file starts
// fresh. Throws PreprocessError, and SourceError for a lexical error (see
// describe()).
class Preprocessor final : public PPTokenCursor,
						   public SourcePositions,
						   private ExpansionEnvironment,
						   private SourceFrameObserver
{
public:
	Preprocessor(const PreprocessorOptions& options,const std::string& path,std::istream* input=nullptr,
        NativeTuDependencyFacts* dependency_facts=nullptr,const driver::NativeCpp2SourceMap* cpp2_map=nullptr);
	~Preprocessor();
    // One-shot observer, used only by the native shared-header batch.
    using HeaderObserver = void (*)(void*, Preprocessor&, uint32_t);
    void observe_first_header(HeaderObserver callback, void* context) {
        header_observer_ = callback;
        header_context_ = context;
    }
    bool resume_first_header(const std::string& path, const std::string& prefix);


	const PPToken& next() override;

	// After consuming the entire translation unit, write its active
	// fixed macros including definitions read in included headers.
	void dump_macros(std::ostream& out) const;

	// The headers entered during preprocessing, with one dot per level.
	void trace_includes(std::ostream& out) const;

	// Physical header paths in include order, once per path. The
	// user-only form omits system headers and all their descendants.
	std::vector<std::string> dependency_headers(bool include_system) const;

	// `file:line:column: message` for an error from this translation unit:
	// the presumed file name and line at its location (16.4), its 1-based
	// byte column, and then for each file that included the location,
	// innermost first, a line `note: included from file:line` naming the
	// #include directive.
	std::string describe(const PreprocessError& error) const;
	std::string describe(const SourceError& error) const;
	// The same for a later phase's error at a translation-unit location.
	std::string describe(uint32_t location, const char* message) const;

	// SourcePositions.
	std::string file_of(uint32_t location) const override;
	uint64_t line_of(uint32_t location) const override;
	uint64_t column_of(uint32_t location) const override;
	bool written_identifier_range(uint32_t location, const std::string& spelling,
		WrittenIdentifierRange& range) const override;
	bool in_system_header(uint32_t location) const override;
    bool has_diagnostic_location(uint32_t location) const override;
    bool diagnostic_token_end(uint32_t location,uint32_t& inclusive_end) const override;
    uint32_t source_error_location(const SourceError&) const;
    using DiagnosticObserver=void(*)(void*,const SourcePositions&,uint32_t,const char*,const char*,const char*);
    void observe_diagnostics(void* context,DiagnosticObserver observer)
    {
        diagnostic_context_=context;diagnostic_observer_=observer;
    }
    void note_diagnostic(uint32_t location,const char* stage,const char* severity,const char* message) const
    {
        if(diagnostic_observer_)diagnostic_observer_(diagnostic_context_,*this,location,stage,severity,message);
    }

	bool allow_cxx_extension(
		uint32_t location, uint8_t edition, const char* message, bool suppressible_in_headers) const override;
	bool allow_c_extension(uint32_t location, CEdition edition, const char* message) const override;
	bool allow_gnu_c_extension(uint32_t location, const char* message) const override;
	void diagnose_c23_literal_ucn(uint32_t location) const override;
	void diagnose_c23_binary_literal(const PPToken& token) const override;
	void diagnose_c90_hex_float(uint32_t location) const override;

	// The translation unit's interned identifiers, shared with the parser.
	IdentifierTable& identifiers() { return identifiers_; }

	// The member alignment `#pragma pack` sets for the classes defined from
	// here on (0 for the natural alignment), which a consumer of the tokens
	// reads as it takes each one.
	const uint32_t* pack_state() const { return &pack_; }

	// Notify the token consumer only when a C floating-environment pragma occurs.
	void observe_c_float_pragma(void* context, void (*observer)(void*, CFloatPragma, CPragmaSetting))
	{
		float_pragma_context_ = context;
		float_pragma_observer_ = observer;
	}
	void observe_visibility_pragma(void* context, void (*observer)(void*, VisibilityPragma))
	{
		visibility_pragma_context_ = context;
		visibility_pragma_observer_ = observer;
	}

	// The location range of the built-in declarations (hosted mode), read
	// before the primary source file's tokens (empty without them).
	uint32_t builtin_begin() const { return builtin_begin_; }
	uint32_t builtin_end() const { return builtin_end_; }

	// A module can be replayed under different, unused -D or -U options.
	// The primary file precedes <command-line> in the location space and
	// headers follow it. Exclude only that synthetic inclusion's actual
	// extent, including its end marker, from a token's identity coordinate.
	uint32_t module_digest_location(uint32_t location) const
	{
		return location < command_line_end_ ? location : location - (command_line_end_ - command_line_begin_);
	}

	PreprocessorCounters counters() const;
	SourceLexicalUsage lexical_usage() const { return source_.lexical_usage(); }

private:
	// One open if-section ([cpp.cond] 16.1).
	struct Conditional
	{
		uint32_t location;
		// A group of the section was taken; later groups are skipped
		// without evaluating their conditions (16.1p6).
		bool taken;
		bool in_else;
	};

	class MacroQuery final : public MacroDefinitionQuery
	{
	public:
		explicit MacroQuery(IdentifierTable& identifiers) : identifiers_(identifiers) {}
		bool is_defined(const char* spelling, uint32_t length) const override;

	private:
		IdentifierTable& identifiers_;
	};

	class LineTokens final : public DefinitionTokens
	{
	public:
		explicit LineTokens(Preprocessor& preprocessor) : preprocessor_(preprocessor)
		{
			if (preprocessor_.modes_.language == 0)
				preprocessor_.source_.current().lexer->capture_macro_spelling(&preprocessor_.macro_spelling_);
		}
		~LineTokens()
		{
			if (preprocessor_.modes_.language == 0)
				preprocessor_.source_.current().lexer->capture_macro_spelling(nullptr);
		}
		const PPToken& next() override { return preprocessor_.source_.next_in_line(); }
		TokenSpelling written_macro_spelling() override
		{
			return preprocessor_.source_.current().lexer->written_macro_spelling();
		}
		void allow_va_args(bool allow) override { preprocessor_.source_.allow_va_args(allow); }
		void check_va_opt(uint32_t location) const override;

	private:
		Preprocessor& preprocessor_;
	};

	// ExpansionEnvironment.
	uint64_t presumed_line(uint32_t location) override;
	TokenSpelling presumed_file_literal(uint32_t location) override;
	TokenSpelling base_file_literal() override;
	bool can_include(const std::string& name, bool angle, bool next, uint32_t at, bool expanded) override;
	unsigned has_embed(const std::vector<PPToken>& operand, uint32_t location) override;
	void check_variadic_omission(const PPToken& invocation, uint32_t definition) const override;
	bool has_feature(const char* spelling, uint32_t length, bool extension) override;
	uint32_t builtin_version(const char* spelling, uint32_t length, uint32_t location) override;
	bool has_target_attribute(const char* spelling, uint32_t length) override;
	bool continue_macro_arguments() override;
	// SourceFrameObserver.
	void leaving_file(const SourceFrame& frame) override;
	void report_spaced_splices(const SourceFrame& frame) const;

	void define_builtin_macros();
	void run_embed(const PPToken& directive);
	struct EmbedOperand;
	EmbedOperand parse_embed(const std::vector<PPToken>& tokens, uint32_t location);
	bool find_embed(const EmbedOperand& operand, std::string& path, uint64_t& size, std::string& snapshot);
	void run_pragma_operator(const PPToken& pragma);
	void run_pragma(const char* text, uint32_t length, uint32_t location);
	void mark_once();

	// Directives (preprocessor_directives.cpp).
	void run_directive();
	void run_conditional(IdentifierRole role, const PPToken& directive);
	void run_elif_else_endif(IdentifierRole role, const PPToken& directive);
	void track_guard(IdentifierRole role);
	void skip_group();
	bool skip_group_directive(const PPToken& name);
	bool evaluate_condition(const PPToken& directive);
	Identifier* conditional_macro(const PPToken& directive, const char* message);
	void check_elif_macro(IdentifierRole role, const PPToken& directive) const;
	void expect_end_of_directive(const PPToken& directive);
	Conditional& innermost_conditional(const PPToken& directive);
	void run_define(const PPToken& directive);
	void run_undef(const PPToken& directive);
	void bind_macro(Identifier* name, MacroDefinition* definition);
	Identifier* read_macro_name(const PPToken& directive);
	void run_include(const PPToken& directive, bool next);
	// The name a replaced #include line spells; `angle` set for `< ... >`.
	std::string read_replaced_include_name(const PPToken& directive, const PPToken& first, bool& angle);
	void include_file(const PPToken& directive, const std::string& name, bool angle, bool next);
	// The file an #include (#include_next with `next`) of the name finds,
	// with its path and search directory index (-1 for none), or null.
	SourceFile* find_include(const std::string& name, bool angle, bool next, std::string& path, int32_t& index);
    SourceFile* open_include_candidate(const std::string& path, const char* group, int32_t index = -1);
    friend class NativeIncludeTrace;
    NativeIncludeTrace* include_trace_ = nullptr;
    NativeTuDependencyFacts* dependency_facts_=nullptr;
    const driver::NativeCpp2SourceMap* cpp2_map_=nullptr;
    const SourceFile* cpp2_primary_=nullptr;
	[[noreturn]] void run_error(const PPToken& directive);
	void run_warning(const PPToken& directive);
	std::string diagnostic_directive_text(const char* directive);
	void run_line(const PPToken& directive);
	void run_pragma_directive();
	bool c_stdc_pragma(const PPToken& token) const;
	static CFloatPragma c_float_pragma(const PPToken& token);
	void apply_c_float_pragma(CFloatPragma pragma, const PPToken& mode, bool complete, uint32_t location);
	void* float_pragma_context_ = nullptr;
	void (*float_pragma_observer_)(void*, CFloatPragma, CPragmaSetting) = nullptr;
	void run_language_pragma(uint32_t location);
	static bool visibility_pragma_name(const PPToken& token);
	void apply_visibility_pragma(const PPToken* operands, unsigned count);
	VisibilityPragma visibility_pragma_;
	std::vector<VisibilityPragma> visibility_pragma_stack_;
	void* visibility_pragma_context_ = nullptr;
	void (*visibility_pragma_observer_)(void*, VisibilityPragma) = nullptr;
	void apply_language_pragma(uint32_t location, const PPToken& name, const PPToken& action, const PPToken& warning);
	static bool language_pragma_family(const PPToken& token);
	static uint8_t extension_group(uint8_t edition) { return static_cast<uint8_t>(1u << ((edition - 11) / 3)); }
	bool allow_extension(uint32_t location, uint8_t group, const char* message) const;
	void run_pack_pragma(const PPToken& directive);
	void apply_pack_pragma(const std::vector<PPToken>& operands);
	enum class MacroPragma : uint8_t
	{
		None,
		Push,
		Pop
	};
	static MacroPragma macro_pragma(const PPToken& name);
	void run_macro_pragma(MacroPragma pragma);
	void apply_macro_pragma(MacroPragma pragma, const PPToken& open, const PPToken& name, const PPToken& close);
	void read_replaced_line(std::vector<PPToken>& tokens);

	Arena arena_;
	IdentifierTable identifiers_;
	PreprocessorNames names_;
	SourceFiles files_;
	// Recorded only from tokens actually returned to the parser. Zero marks a
	// macro-produced or ambiguous location, never a guessed lexical extent.
	std::map<uint32_t, uint32_t> written_identifier_ends_;
    void* diagnostic_context_=nullptr;
    DiagnosticObserver diagnostic_observer_=nullptr;

    HeaderObserver header_observer_ = nullptr;
    void* header_context_ = nullptr;
	SourceStack source_;
	MacroExpansionState macro_state_;
	MacroExpander expander_;
	MacroExpander* directive_expander_;
	MacroQuery macro_query_;
	ControllingExpressionEvaluator evaluator_;
	MacroDefinitionParser definition_parser_;
	PPLexer::MacroSpellingScratch macro_spelling_;
	SourceFile* predefined_;
	TokenSpelling base_file_literal_ = {};
	// The location ranges of the command-line definitions and of the host
	// compiler's predefined macros (hosted mode), which later definitions
	// replace.
	uint32_t command_line_begin_;
	uint32_t command_line_end_;
	uint32_t host_predefines_begin_;
	uint32_t host_predefines_end_;
	uint32_t builtin_begin_;
	uint32_t builtin_end_;
	// Quote-only directories, then the -I and system directories.
	// Includes retain the index in this combined chain for #include_next.
	std::vector<std::string> include_paths_;
    std::string native_sdk_root_;
    std::vector<PinnedSdkHeader> native_sdk_headers_;
	std::vector<std::string> embed_paths_;
	std::vector<std::pair<std::string, bool>> embed_dependencies_;
	size_t angle_paths_;
	size_t system_paths_;
	std::string missing_headers_note_;
	bool hosted_;
	bool assembler_;
	FeatureModes modes_;
	bool wasm_attributes_;
	std::vector<Conditional> conditionals_;
	// The sections nested in a group being skipped: whether each is in its
	// #else group.
	SkippedSectionStack skipped_sections_;
	std::unordered_set<FileIdentity, FileIdentityHash> once_files_;
	std::vector<PPToken> line_tokens_;
	telemetry::Counter directives_;
	telemetry::Counter skipped_directives_;
	telemetry::Counter includes_;
	telemetry::Counter guarded_skips_;
	bool finished_;
	// #pragma pack: the packing in effect and the pushed ones.
	uint32_t pack_;
	std::vector<uint32_t> pack_stack_;
	// Each name has its own stack. An undefined binding is saved as nullptr.
	struct SavedMacro
	{
		MacroDefinition* binding;
		SavedMacro* next;
	};
	FlatMap<uint32_t, SavedMacro*, std::hash<uint32_t>> saved_macros_;
	SavedMacro* free_saved_macros_ = nullptr;
	ExtensionWarnings extension_warnings_;
	bool splice_errors_;
	bool warn_system_headers_;
	bool warnings_as_errors_;
	bool suppress_warnings_;
	uint8_t ignored_extension_groups_ = 0;
	std::vector<uint8_t> saved_extension_groups_;
	// A sparse location history, with inherited settings recorded on entry
	// and a changed setting recorded at resumption of an including file.
	std::map<uint32_t, uint8_t> extension_group_changes_;
};
