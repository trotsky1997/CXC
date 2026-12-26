#pragma once

#include <iosfwd>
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

void PrintEditorFacts(const syntax::TranslationUnit&, const SourcePositions&,
                      const std::string& unit_id, std::ostream&,
                      const SemanticGraph* graph = nullptr, const std::string& device = "cpu",
                      const SourceLexicalUsage* lexical_usage = nullptr);

namespace editor_dump_detail {
void WriteString(std::ostream&, const std::string&);
const Type* ExpectedType(const ExprFacts&);
}
} // namespace sema
