#pragma once

#include <cstdint>

#include "syntax/ast.h"

namespace sema {
struct Binding;
struct Type;
}

namespace sema {

enum class EditorExpectedContext : uint8_t { initializer, call_argument, return_value };

// Visits source-backed syntax in written order. Named bindings use the parser's
// identifier token; other declarations retain the syntax node's point.
class EditorWalkVisitor
{
public:
	virtual ~EditorWalkVisitor() = default;
	virtual void expression(const syntax::Expr&) {}
	virtual void contextual_type(const syntax::Expr&, const Type&, EditorExpectedContext) {}
	virtual void expression_statement(const syntax::ExpressionStmt&) {}
	virtual void return_statement(const syntax::ValueStmt&) {}
	virtual void escaping_noexcept_throw(uint32_t) {}
	virtual void deduced_binding(const sema::Binding&, uint32_t) {}
	virtual void binding(const sema::Binding&, uint32_t declaration_location) {}
	virtual void named_binding(const sema::Binding& value, const Identifier&, uint32_t location)
	{
		binding(value, location);
	}
};

// Traversal is iterative and bounded. Nodes beyond the per-call budget are
// skipped. Callbacks receive only nodes
// present in the supplied syntax tree and bindings attached to those nodes.
struct EditorWalkOptions
{
	uint32_t node_budget = 1u << 20;
};

struct EditorWalkResult { uint32_t visited=0; bool complete=true; };
EditorWalkResult WalkEditorFacts(const syntax::TranslationUnit&, EditorWalkVisitor&,
	EditorWalkOptions = {});

} // namespace sema
