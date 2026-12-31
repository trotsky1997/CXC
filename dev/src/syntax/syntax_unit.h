#pragma once

#include <string>

#include "lex/post_tokenizer.h"
#include "preprocess/preprocessor.h"
#include "support/internal_error.h"
#include "support/memory/arena.h"
#include "syntax/ast.h"
#include "syntax/parse_token_stream.h"
#include "syntax/parser.h"
#include "syntax/module_probe.h"

namespace cxc::support { struct PhaseCounter; }
namespace syntax {
class OrdinaryModuleGraph;

// One translation unit through translation phases 1-7 and parsing. It owns
// what the tree refers to: the preprocessor (source images, interned
// identifiers, token spellings), the token stream's spelling arena and the
// syntax arena, all released together with this object.
class SyntaxUnit
{
public:
	// Throws PreprocessError if the source cannot be opened. Only syntax-only
	// exercises use lexical hints for undeclared names.
	SyntaxUnit(const PreprocessorOptions& options,const std::string& path,bool syntax_only=false,
        NativeTuDependencyFacts* dependency_facts=nullptr,std::istream* input=nullptr,
        const driver::NativeCpp2SourceMap* cpp2_map=nullptr);

	// Parses the unit; false after a preprocessing, lexical or syntax error,
	// described by error().
	bool parse();

    // Internal, single-use syntax inspection; does not populate tree_.
    bool inspect_module_source(ModuleIntentDocument&, bool scan = false, bool provider = false,
                               OrdinaryModuleSyntax* ordinary = nullptr);
    bool parse_ordinary_graph(OrdinaryModuleGraph&, const PreprocessorOptions&, NativeTuDependencyFacts*,
                              void*,Preprocessor::DiagnosticObserver);
    bool parse_ordinary_module(ModuleIntentDocument&, const std::string&, OrdinaryModuleSyntax&);
    // A validated primary provider projects the real parsed declaration AST
    // into the same semantic pipeline; never reparses source text.
    bool parse_module_provider(ModuleIntentDocument&, const std::string&, bool allow_imports=false);
    bool parse_module_importer(ModuleIntentDocument&);

    Slice<Decl*> complete_prefix() { return parser_.complete_prefix(); }
    void observe_first_header(Preprocessor::HeaderObserver observer, void* context)
    {
        preprocessor_.observe_first_header(observer, context);
    }
	const TranslationUnit& tree() const { return *tree_; }
	const std::string& error() const { return error_; }
    void observe_diagnostics(void* context,Preprocessor::DiagnosticObserver observer)
    {
        preprocessor_.observe_diagnostics(context,observer);
    }

	const NativeModuleSyntax* unsupported_module() const { return has_unsupported_module_ ? &unsupported_module_ : nullptr; }
	// The unit's interned identifiers (semantic analysis interns the keys
	// of operator and special member names there).
	IdentifierTable& identifiers() { return preprocessor_.identifiers(); }
	// The presumed file and line of tree locations.
	const SourcePositions& positions() const;
	// Physical range of declarations injected by the compiler itself.
	uint32_t builtin_begin() const { return preprocessor_.builtin_begin(); }
	uint32_t builtin_end() const { return preprocessor_.builtin_end(); }
	std::vector<std::string> dependency_headers(bool include_system) const
	{
		return preprocessor_.dependency_headers(include_system);
	}
	// A diagnostic at a tree location, with its source position.
	std::string describe(uint32_t location, const char* message) const;
	// An internal error raised while the unit is processed, its location
	// (if it has one) rendered into the message as describe() renders it.
	InternalError locate(const InternalError& error) const;
	ParserCounters counters() const { return parser_.counters(); }
	PreprocessorCounters preprocessor_counters() const { return preprocessor_.counters(); }
	SourceLexicalUsage lexical_usage() const { return preprocessor_.lexical_usage(); }
	uint64_t spelling_bytes() const { return spellings_.bytes_reserved(); }

private:
    // Select the timed cursor once. The ordinary token loop stays unchanged.
    struct TimedCursor final : PPTokenCursor {
        Preprocessor& pp;
        cxc::support::PhaseCounter* counter;
        TimedCursor(Preprocessor&,NativeTuDependencyFacts*);
        const PPToken& next() override;
        PPTokenCursor& select();
    };
	Preprocessor preprocessor_;
    TimedCursor timed_;
	PostTokenizer post_tokens_;
	Arena spellings_;
	Arena arena_;
	ParseTokenStream tokens_;
	Parser parser_;
	TranslationUnit* tree_;
	std::string error_;
	NativeModuleSyntax unsupported_module_;
	bool has_unsupported_module_ = false;
    friend class OrdinaryModuleGraph;
    OrdinaryModuleGraph* module_graph_=nullptr;
};

} // namespace syntax
