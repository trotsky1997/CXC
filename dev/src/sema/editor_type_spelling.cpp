#include "sema/editor_type_spelling.h"

#include <string>
#include <utility>

#include "sema/semantic_dump.h"

namespace sema {
namespace {

using Status = EditorTypeSpellingStatus;
using Result = EditorTypeSpellingResult;

Result Unsupported()
{
	return {Status::Unsupported, {}};
}

Result Spell(const Type* type)
{
	if (type == nullptr)
		return {Status::NullType, {}};

	// Ask the existing CXC semantic dumper only for a fundamental type. This
	// preserves the project's target-aware names without consulting the host
	// compiler or interpreting FundamentalType values independently.
	if (type->kind == TypeKind::Fundamental)
	{
		std::string spelling;
		AppendTypeSpelling(type, spelling);
		if (type->cv & kRestrict)
			return Unsupported();
		return {Status::Supported, std::move(spelling)};
	}

	if (type->kind == TypeKind::Pointer)
	{
		Result child = Spell(type->element);
		if (child.status != Status::Supported)
			return child;
		child.spelling += " *";
		if (type->cv & kConst)
			child.spelling += " const";
		if (type->cv & kVolatile)
			child.spelling += " volatile";
		if (type->cv & kAtomic)
			child.spelling += " _Atomic";
		if (type->cv & kRestrict)
			child.spelling += " restrict";
		return child;
	}

	if (type->kind == TypeKind::LValueReference || type->kind == TypeKind::RValueReference)
	{
		if (type->cv != 0)
			return Unsupported();
		Result child = Spell(type->element);
		if (child.status != Status::Supported)
			return child;
		child.spelling += type->kind == TypeKind::LValueReference ? " &" : " &&";
		return child;
	}

	if (type->kind == TypeKind::Array)
	{
		if (type->cv != 0 || type->owner != nullptr || type->runtime_array() || type->c_array_star())
			return Unsupported();
		Result child = Spell(type->element);
		if (child.status != Status::Supported)
			return child;
		child.spelling += "[";
		if (type->has_array_bound())
			child.spelling += std::to_string(type->bound);
		else if (type->zero_length_array())
			child.spelling += "0";
		child.spelling += "]";
		return child;
	}

	// Nominal names, functions, member pointers, template-dependent types,
	// vectors, complex types and template argument records need identity or
	// context not represented by a portable spelling in this API.
	return Unsupported();
}

} // namespace

EditorTypeSpellingResult SpellEditorType(const Type* type)
{
	return Spell(type);
}

} // namespace sema
