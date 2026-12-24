#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "sema/editor_lint_facts.h"
#include "sema/editor_walk.h"

namespace sema {

enum class EditorLifetimeObservationKind : uint8_t
{
	Unknown,
	ReturnsKnownLocalStorageReference,
	KnownOwnershipInvalidation
};

// A stable identity supplied by the semantic graph. It is opaque here: the
// lifetime collector neither derives identity from a name nor guesses it from
// source text.
struct EditorLifetimeObjectId
{
	uint64_t value = 0;
	bool known = false;
};

struct EditorLifetimeObservation
{
	EditorLifetimeObservationKind kind = EditorLifetimeObservationKind::Unknown;
	EditorBytePoint point;
	EditorLifetimeObjectId object;
	std::string type;
};

// The graph adapter supplies only facts it can prove. In particular, a null
// result means that the available semantic graph does not establish whether
// an expression returns a local reference or invalidates ownership.
class EditorLifetimeSource
{
public:
	virtual ~EditorLifetimeSource() = default;
	virtual EditorLifetimeObservation observation(const syntax::Expr&) const = 0;
};

// Established direct return binding to a named automatic local object.
const Entity* ClassifyEditorDanglingReturn(const syntax::ValueStmt&);

std::vector<EditorLifetimeObservation> CollectEditorLifetimeObservations(
	const syntax::TranslationUnit&, const EditorLifetimeSource&,
	EditorWalkOptions options = {});

} // namespace sema
