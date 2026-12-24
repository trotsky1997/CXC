#pragma once

#include <string>

#include "sema/semantic_types.h"

namespace sema {

enum class EditorTypeSpellingStatus
{
	Supported,
	NullType,
	Unsupported
};

struct EditorTypeSpellingResult
{
	EditorTypeSpellingStatus status;
	std::string spelling;
};

// Produces a deterministic spelling for the editor-supported subset of the
// semantic type model. Unsupported semantic entities are reported explicitly.
EditorTypeSpellingResult SpellEditorType(const Type* type);

} // namespace sema
