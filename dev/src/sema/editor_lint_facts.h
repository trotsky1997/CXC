#pragma once

#include <cstdint>
#include <ostream>
#include <string>
#include <vector>

#include "sema/expression_facts.h"
#include "sema/editor_walk.h"

namespace sema {

enum class EditorConversionLint : uint8_t
{
	IntegerRangeExclusion,
	FloatWidthReduction,
	FloatToIntDomain
};

// Physical source coordinates. An unavailable offset is never inferred from
// the opaque syntax location. Offset zero is a valid physical byte offset.
struct EditorBytePoint
{
	std::string file;
	uint64_t byte = 0;
	bool known = false;
};

struct EditorConversionFact
{
	EditorConversionLint kind;
	EditorBytePoint point;
	std::string sourceType;
	std::string destinationType;
};

// Supplies the semantic facts and physical source provenance associated with
// each written expression in the same translation unit as the walk. Return
// null for an expression without published semantic facts. A point may be
// unknown, including when a macro location cannot be mapped unambiguously.
class EditorLintSource
{
public:
	virtual ~EditorLintSource() = default;
	virtual const ExprFacts* facts(const syntax::Expr&) const = 0;
	virtual EditorBytePoint point(const syntax::Expr&) const = 0;
};

// Classifies the standard conversion applied to the expression's type.
// Returns false for unsupported types and conversions. The classification
// describes type ranges or domains and makes no claim about the value.
bool ClassifyEditorConversion(const ExprFacts&, EditorConversionLint&);

// A typed observation, not a whole-function optional-state proof.
enum class EditorOptionalState : uint8_t { Unknown, DisengagedTemporary };
struct EditorOptionalValueAccess {
    const syntax::Expr* member = nullptr;
    const Type* receiver_type = nullptr;
    EditorOptionalState state = EditorOptionalState::Unknown;
};
bool ObserveEditorOptionalValueAccess(const syntax::Expr&, EditorOptionalValueAccess&);

// Root expression of a written expression statement. Parentheses are transparent.
const syntax::Expr* DiscardedDirectNonvoidCall(const syntax::ExpressionStmt&);

std::vector<EditorConversionFact> CollectEditorConversionFacts(
	const syntax::TranslationUnit&, const EditorLintSource&,
	EditorWalkOptions options = {});

// Writes a JSON array. Unknown physical points are represented by null.
void WriteEditorConversionFacts(std::ostream&,
	const std::vector<EditorConversionFact>&);

} // namespace sema
