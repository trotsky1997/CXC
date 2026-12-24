#include "sema/editor_type_spelling.h"

#include <cassert>

#include "sema/semantic_dump.h"

namespace sema {
namespace {

// These focused checks use semantic Type records directly, the same object
// representation stored and interned by the CXC type table. Fundamental names
// are obtained from CXC's own dumper, so the test does not encode target
// fundamental spellings.
void EditorTypeSpellingUnit()
{
	Type fundamental{};
	fundamental.kind = TypeKind::Fundamental;
	const EditorTypeSpellingResult fundamental_result = SpellEditorType(&fundamental);
	assert(fundamental_result.status == EditorTypeSpellingStatus::Supported);
	assert(!fundamental_result.spelling.empty());

	Type pointer{};
	pointer.kind = TypeKind::Pointer;
	pointer.element = &fundamental;
	const EditorTypeSpellingResult pointer_result = SpellEditorType(&pointer);
	assert(pointer_result.status == EditorTypeSpellingStatus::Supported);
	assert(pointer_result.spelling == fundamental_result.spelling + " *");

	Type lvalue_reference{};
	lvalue_reference.kind = TypeKind::LValueReference;
	lvalue_reference.element = &fundamental;
	const EditorTypeSpellingResult lvalue_result = SpellEditorType(&lvalue_reference);
	assert(lvalue_result.status == EditorTypeSpellingStatus::Supported);
	assert(lvalue_result.spelling == fundamental_result.spelling + " &");

	Type rvalue_reference{};
	rvalue_reference.kind = TypeKind::RValueReference;
	rvalue_reference.element = &fundamental;
	const EditorTypeSpellingResult rvalue_result = SpellEditorType(&rvalue_reference);
	assert(rvalue_result.status == EditorTypeSpellingStatus::Supported);
	assert(rvalue_result.spelling == fundamental_result.spelling + " &&");

	Type array{};
	array.kind = TypeKind::Array;
	array.element = &fundamental;
	array.bound = 4;
	const EditorTypeSpellingResult array_result = SpellEditorType(&array);
	assert(array_result.status == EditorTypeSpellingStatus::Supported);
	assert(array_result.spelling == fundamental_result.spelling + "[4]");

	Type unsupported{};
	unsupported.kind = TypeKind::Function;
	assert(SpellEditorType(&unsupported).status == EditorTypeSpellingStatus::Unsupported);
	assert(SpellEditorType(nullptr).status == EditorTypeSpellingStatus::NullType);
}

// Kept as a source-level unit entry point for the repository's unit harness.
// The harness can call this function without requiring host compiler type
// lookup or external process execution.
void RunEditorTypeSpellingUnit()
{
	EditorTypeSpellingUnit();
}

} // namespace
} // namespace sema
