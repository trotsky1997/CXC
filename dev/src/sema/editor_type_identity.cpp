#include "sema/editor_type_identity.h"

#include <utility>

#include "sema/semantic_dump.h"

namespace sema {

EditorTypeTable::EditorTypeTable(std::size_t capacity) : capacity_(capacity)
{
	rows_.reserve(capacity);
	ids_.reserve(capacity);
}

uint32_t EditorTypeTable::intern(const Type* type)
{
	if (type == nullptr)
		return 0;
	const auto found = ids_.find(type);
	if (found != ids_.end())
		return found->second;
	if (rows_.size() >= capacity_ || rows_.size() >= UINT32_MAX)
		return 0;

	const uint32_t element_id = type->element == nullptr ? 0 : intern(type->element);
	if (type->element != nullptr && element_id == 0)
		return 0;

	uint32_t owner_id = 0;
	if (type->kind == TypeKind::MemberPointer)
	{
		if (!type->owner) return 0;
		owner_id = intern(type->owner);
		if (owner_id == 0)
			return 0;
	}

	std::vector<uint32_t> parameter_ids;
	if (type->kind == TypeKind::Function || type->kind == TypeKind::Pack)
	{
		parameter_ids.reserve(type->param_count);
		for (uint32_t i = 0; i < type->param_count; ++i)
		{
			const uint32_t parameter_id = intern(type->params[i]);
			if (parameter_id == 0)
				return 0;
			parameter_ids.push_back(parameter_id);
		}
	}

	// Children may have consumed the remaining capacity during recursion.
	if (rows_.size() >= capacity_ || rows_.size() >= UINT32_MAX)
		return 0;

	const uint32_t id = static_cast<uint32_t>(rows_.size() + 1);
	EditorTypeRow row{id, type, {}, type->kind, type->cv, type->ref, element_id,
		std::move(parameter_ids), type->variadic, owner_id};
	AppendTypeSpelling(type, row.spelling);
	rows_.push_back(std::move(row));
	ids_.emplace(type, id);
	return id;
}

} // namespace sema
