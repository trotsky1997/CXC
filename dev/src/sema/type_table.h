#pragma once

#include <cstdint>
#include "target_model.h"
#include <vector>

#include "sema/semantic_graph.h"
#include "types/fundamental_type_count.h"
#include "sema/subobject_address.h"
#include "support/flat_map.h"
#include "support/memory/arena.h"
#include "support/memory/zeroed_slots.h"
#include "support/telemetry.h"

namespace sema {

// Interns the types of one translation unit in an open-addressed table
// keyed by structure, so each distinct type is created once and compared by
// address. Constructors apply the type rules that are properties of type
// formation itself: cv-qualifying an array qualifies its elements (8.3.4p1),
// cv-qualifiers on references and functions introduced through a typedef
// are ignored (8.3.2p1, 8.3.5p6), and references collapse (8.3.2p6).
// Validity (no pointer to reference, no array of functions, ...) is the
// caller's to check.
class TypeTable
{
public:
	explicit TypeTable(
		Arena& arena, bool plain_char_unsigned = false, target_model::Target target = target_model::Target::Linux);
	target_model::Target target() const { return target_; }
	target_model::DataLayout layout() const { return target_model::data_layout(target_); }
	unsigned fundamental_size(FundamentalType type) const { return FundamentalTypeSize(type, target_); }

	const Type* fundamental(FundamentalType type) const { return fundamentals_[static_cast<unsigned>(type)]; }
	const Type* size_type() const
	{
		return fundamental(
			target_model::is_i386(target_) ? FundamentalType::UnsignedInt : FundamentalType::UnsignedLongInt);
	}
	// Add the C++20-only type before analysis; earlier modes keep their
	// original allocation order and do not intern an unused char8_t.
	void enable_char8();
	// (Adding no qualifier it lacks is the type itself, without a call.)
	const Type* qualified(const Type* type, uint8_t cv)
	{
		return cv == 0 || (type->cv | cv) == type->cv ? type : qualified_anew(type, cv);
	}
	const Type* qualified_anew(const Type* type, uint8_t cv);
	const Type* c_typeof_unqualified(const Type* type);
	const Type* pointer(const Type* pointee);
	const Type* reference(const Type* referee, bool rvalue);
	const Type* member_pointer(const Type* owner, const Type* member);
	// `dependent_bound`: the placeholder of a bound that depends on
	// template parameters (`bound` 0).
	const Type* array(const Type* element, uint64_t bound, const Type* dependent_bound = nullptr,
		const syntax::Expr* runtime_bound = nullptr, bool zero_length = false);
	const Type* c_array_star(const Type* element);
	// `dependent_size`: the placeholder of a lane type or size that depends
	// on template parameters (`lanes` 0), a byte size if `bytes`.
	const Type* vector(const Type* lane, uint64_t lanes, const Type* dependent_size = nullptr, bool bytes = false,
		bool extended = false);
	const Type* mode(const Type* element, FundamentalType target, bool complex_mode = false);
	const Type* complex(const Type* element);
	const Type* bit_int(unsigned width, bool is_unsigned);
	const Type* block_pointer(const Type* function);
	const Type* function(const Type* result, const Type* const* params, uint32_t count, bool variadic, uint8_t cv,
		RefQualifier ref, const Type* exception = nullptr);
	const Type* c_unprototyped(const Type* function);
	// That function type if some declaration already formed it, else null
	// (nothing interned).
	const Type* find_function(const Type* result, const Type* const* params, uint32_t count, bool variadic, uint8_t cv,
		RefQualifier ref) const;
	// The type of a class, enumeration or template parameter entity.
	const Type* named(TypeKind kind, Entity* entity);
	const Type* transparent_union(const Type* type);
	// Template arguments: an integral constant of `type` (an
	// unqualified integral or enumeration type), an argument pack of
	// `count` elements, and a pack expansion of `pattern`.
	const Type* value(const Type* type, uint64_t bits);
	const Type* aggregate_value(const Type* type, const Type* const* elements, uint32_t count, uint32_t active_member);
	// A pointer or reference argument (14.3.2): of `type` (a pointer,
	// std::nullptr_t or lvalue reference type), designating `entity` (a
	// variable or function; null for a null pointer).
	const Type* address(const Type* type, Entity* entity);
	const Type* subobject_address(const Type* type, Entity* entity, const SubobjectAddress& address);
	const UnionSelection* union_selection(const UnionSelection* outer, const DataMember* member, int64_t offset);
	const Type* pack(const Type* const* elements, uint32_t count);
	const Type* expansion(const Type* pattern);
	// A bound parameter pack: the argument pack `pack` of the
	// positional parameter `parameter`, at `level` from the outermost
	// template.
	const Type* bound_pack(const Type* pack, Entity* parameter, uint32_t level);
	// A parameter's type in the function's signature (8.3.5p5).
	const Type* adjusted_parameter(const Type* type);

	uint32_t size() const { return count_; }
	// Actual structural interning calls, successful existing-type reuse,
	// and occupied/empty table positions examined. Trivial fundamental
	// access and cv no-op do not enter the table and are not counted.
	telemetry::Counter intern_requests() const { return intern_requests_; }
	telemetry::Counter intern_hits() const { return intern_hits_; }
	telemetry::Counter intern_probes() const { return intern_probes_; }

private:
	const Type* intern(const Type& key);
	const Type* intern_hashed(const Type& key, uint32_t hash);
	const Type* intern_array(const Type& key);
	const Type* insert(const Type& key, uint32_t hash, uint32_t index);
	const Type* canonical_of(const Type& type);
	static uint32_t hash_of(const Type& type, const syntax::Expr* runtime_bound = nullptr);
	static bool same(const Type& a, const Type& b);
	void grow();

	struct Slot
	{
		uint32_t hash;
		const Type* type;
		static bool zeroed_representation() noexcept {
			const Slot zero{};
			return cxc::support::zeroed_slot_field(zero.hash)&&cxc::support::zeroed_slot_field(zero.type);
		}
	};

	Arena& arena_;
	const target_model::Target target_;
	cxc::support::ZeroedSlots<Slot> slots_;
	// slots_.size() - 1, the probes' index mask.
	uint32_t mask_ = 255;
	uint32_t count_;
	telemetry::Counter intern_requests_ = 0, intern_hits_ = 0, intern_probes_ = 0;
	const Type* fundamentals_[kFundamentalTypeCount];
	// Scratch for canonical function parameters and array qualifier removal.
	std::vector<const Type*> scratch_;
	struct UnionSelectionHash
	{
		size_t operator()(const UnionSelection& selection) const;
	};
	struct SubobjectAddressHash
	{
		size_t operator()(const SubobjectAddress& address) const;
	};
	struct InternedTypeHash
	{
		size_t operator()(const Type* type) const { return type->hash; }
	};
	FlatMap<UnionSelection, const UnionSelection*, UnionSelectionHash> union_selections_;
	FlatMap<SubobjectAddress, const SubobjectAddress*, SubobjectAddressHash> subobject_addresses_;
	FlatMap<const Type*, const Type*, InternedTypeHash> c_unqualified_arrays_;
};

} // namespace sema
