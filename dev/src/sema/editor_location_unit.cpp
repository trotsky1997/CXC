#include "sema/editor_location.h"

#include "syntax/syntax_unit.h"

namespace sema {

EditorLocation editor_location(const syntax::SyntaxUnit& unit, const syntax::Decl& decl,
	const SourceByteRange* range)
{
	return editor_location(unit.positions(), decl.location, range);
}

EditorLocation editor_location(const syntax::SyntaxUnit& unit, const syntax::Expr& expr,
	const SourceByteRange* range)
{
	return editor_location(unit.positions(), expr.location, range);
}

EditorLocation editor_location(const syntax::SyntaxUnit& unit, const syntax::NameComponent& name,
	const SourceByteRange* range)
{
	return editor_location(unit.positions(), name.location, range);
}

} // namespace sema
