#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

#include "sema/semantic_types.h"

namespace sema {

// A snapshot-local identity row. IDs start at 1; 0 means that a referenced
// type was null or the table reached its configured capacity.
struct EditorTypeRow
{
	uint32_t id;
	const Type* type;
	std::string spelling;
	TypeKind kind;
	uint8_t cv;
	RefQualifier ref;
	uint32_t element_id;
	std::vector<uint32_t> parameter_ids;
	bool variadic;
	// Only a member pointer has a class owner in the editor identity.
	uint32_t owner_id;
};

// Interns actual Type addresses for one semantic snapshot. IDs are sequential
// within this table and are not stable across snapshots.
class EditorTypeTable
{
public:
	explicit EditorTypeTable(std::size_t capacity = 65535);

	// Returns the existing or newly assigned ID, or 0 for null, exhausted
	// capacity, or an uninternable child type.
	uint32_t intern(const Type* type);
	const std::vector<EditorTypeRow>& rows() const { return rows_; }

private:
	std::size_t capacity_;
	std::unordered_map<const Type*, uint32_t> ids_;
	std::vector<EditorTypeRow> rows_;
};

// The harness supplies two distinct class types and a fundamental type from
// a live semantic snapshot. Their semantic graph must outlive the call.
bool EditorTypeIdentityUnitTest(const Type* first_class, const Type* second_class,
	const Type* fundamental);

} // namespace sema
