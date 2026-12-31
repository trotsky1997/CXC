#pragma once

#include "support/dump_output_fwd.h"
#include <string>

class SourcePositions;
struct SourceLexicalUsage;

namespace syntax {
struct TranslationUnit;
}

namespace sema {
struct ExprFacts;
struct SemanticGraph;
struct Type;

bool PrintEditorFacts(const syntax::TranslationUnit&, const SourcePositions&,
                      const std::string& unit_id, cxc::support::DumpOutput&,
                      const SemanticGraph* graph = nullptr, const std::string& device = "cpu",
                      const SourceLexicalUsage* lexical_usage = nullptr);

namespace editor_dump_detail {
const Type* ExpectedType(const ExprFacts&);
}
} // namespace sema
