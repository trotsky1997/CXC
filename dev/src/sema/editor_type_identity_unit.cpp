#include "sema/editor_type_identity.h"

#include <vector>

namespace sema {

bool EditorTypeIdentityUnitTest(const Type* first_class, const Type* second_class,
	const Type* fundamental)
{
	if (first_class == nullptr || second_class == nullptr || fundamental == nullptr ||
		first_class == second_class || first_class->kind != TypeKind::Class ||
		second_class->kind != TypeKind::Class || fundamental->kind != TypeKind::Fundamental)
		return false;

	// Construct structural types using the live nominal and fundamental types
	// supplied by the harness. All referenced records remain alive for each table.
	Type first_member{};
	first_member.kind = TypeKind::MemberPointer;
	first_member.element = fundamental;
	first_member.owner = first_class;
	first_member.cv = kConst;
	Type second_member = first_member;
	second_member.owner = second_class;

	const Type* const pack_elements[] = {&first_member, fundamental, &first_member, &second_member};
	Type pack{};
	pack.kind = TypeKind::Pack;
	pack.param_count = 4;
	pack.params = pack_elements;

	const Type* const function_params[] = {&second_member, fundamental};
	Type function{};
	function.kind = TypeKind::Function;
	function.element = fundamental;
	function.params = function_params;
	function.param_count = 2;
	function.cv = kConst;
	function.ref = RefQualifier::LValue;
	function.variadic = true;

	EditorTypeTable table;
	const uint32_t pack_id = table.intern(&pack);
	const uint32_t first_id = table.intern(&first_member);
	const uint32_t second_id = table.intern(&second_member);
	const uint32_t fundamental_id = table.intern(fundamental);
	const uint32_t first_owner_id = table.intern(first_class);
	const uint32_t second_owner_id = table.intern(second_class);
	const uint32_t function_id = table.intern(&function);
	if (!pack_id || !first_id || !second_id || !fundamental_id || !first_owner_id ||
		!second_owner_id || !function_id || first_id == second_id || first_owner_id == second_owner_id)
		return false;
	const auto& rows = table.rows();
	const auto& first_row = rows[first_id - 1];
	const auto& second_row = rows[second_id - 1];
	const auto& pack_row = rows[pack_id - 1];
	const auto& function_row = rows[function_id - 1];
	if (first_row.type != &first_member || first_row.kind != TypeKind::MemberPointer ||
		first_row.cv != kConst || first_row.element_id != fundamental_id ||
		first_row.owner_id != first_owner_id || second_row.owner_id != second_owner_id ||
		first_owner_id >= first_id || second_owner_id >= second_id || fundamental_id >= first_id ||
		first_id >= pack_id || second_id >= pack_id ||
		pack_row.parameter_ids != std::vector<uint32_t>{first_id, fundamental_id, first_id, second_id} ||
		function_row.element_id != fundamental_id || function_row.owner_id != 0 ||
		function_row.parameter_ids != std::vector<uint32_t>{second_id, fundamental_id} ||
		function_row.cv != kConst || function_row.ref != RefQualifier::LValue || !function_row.variadic ||
		table.intern(&pack) != pack_id || table.intern(nullptr) != 0)
		return false;

	// A function's owner is its exception specification. It must not become
	// an editor class owner or consume a row solely through the owner field.
	const Type* const exception_parameters[] = {fundamental};
	Type exception_function = function;
	exception_function.param_count = 1;
	exception_function.params = exception_parameters;
	exception_function.owner = second_class;
	EditorTypeTable function_table;
	const uint32_t exception_function_id = function_table.intern(&exception_function);
	if (!exception_function_id || function_table.rows()[exception_function_id - 1].owner_id != 0)
		return false;
	for (const auto& row : function_table.rows())
		if (row.type == second_class)
			return false;

	// An absent owner remains 0 for types without a class owner.
	Type pointer{};
	pointer.kind = TypeKind::Pointer;
	pointer.element = fundamental;
	EditorTypeTable pointer_table;
	const uint32_t pointer_id = pointer_table.intern(&pointer);
	if (!pointer_id || pointer_table.rows()[pointer_id - 1].owner_id != 0 ||
		pointer_table.rows()[pointer_id - 1].element_id == 0)
		return false;

	// Children can fill the table even when the parent initially fits.
	EditorTypeTable limited(2);
	if (limited.intern(&first_member) != 0 || limited.rows().size() != 2 ||
		limited.intern(fundamental) == 0 || limited.intern(first_class) == 0 ||
		limited.intern(&first_member) != 0 || limited.rows().size() != 2)
		return false;
	EditorTypeTable zero(0);
	if (zero.intern(fundamental) != 0 || !zero.rows().empty())
		return false;
	Type missing_owner = first_member;
	missing_owner.owner = nullptr;
	EditorTypeTable malformed;
	if (malformed.intern(&missing_owner) != 0) return false;
	EditorTypeTable enough(3);
	const uint32_t member_id = enough.intern(&first_member);
	return member_id == 3 && enough.intern(&first_member) == member_id && enough.rows().size() == 3;
}

} // namespace sema
