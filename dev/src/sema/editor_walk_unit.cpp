#include "sema/editor_walk.h"

#include <cassert>
#include <vector>

namespace sema {
namespace {

class RecordingVisitor final : public EditorWalkVisitor
{
public:
	void expression(const syntax::Expr& node) override { expressions.push_back(&node); }
	std::vector<const syntax::Expr*> expressions;
};

} // namespace

// A tiny real syntax tree assembled without parser or arena dependencies.
// Kept as a callable unit entry point so the workspace's test harness can
// invoke it without adding a command-line interface.
void EditorWalkUnit()
{
	syntax::LiteralExpr literal{};
	literal.kind = syntax::ExprKind::Literal;
	literal.location = 12;

	syntax::ParenExpr paren{};
	paren.kind = syntax::ExprKind::Paren;
	paren.location = 11;
	paren.inner = &literal;

	syntax::ExpressionStmt statement{};
	statement.kind = syntax::StmtKind::Expression;
	statement.location = 10;
	statement.expression = &paren;

	syntax::Stmt* items[] = { &statement };
	syntax::CompoundStmt body{};
	body.kind = syntax::StmtKind::Compound;
	body.location = 9;
	body.items = syntax::CompoundItems{ items, 1, 0 };

	syntax::TranslationUnit unit{};
	RecordingVisitor visitor;
	WalkEditorFacts(unit, visitor);
	assert(visitor.expressions.empty());

	// Exercise the same traversal through a function definition.
	syntax::FunctionDecl function{};
	function.kind = syntax::DeclKind::Function;
	function.location = 8;
	function.body.body = &body;
	syntax::Decl* declarations[] = { &function };
	unit.declarations = syntax::Slice<syntax::Decl*>{ declarations, 1 };
	WalkEditorFacts(unit, visitor);
	assert(visitor.expressions.size() == 2);
	assert(visitor.statements.size() == 1 && visitor.statements.front() == &statement);
	assert(visitor.expressions[0] == &paren);
	assert(visitor.expressions[1] == &literal);
}

} // namespace sema
