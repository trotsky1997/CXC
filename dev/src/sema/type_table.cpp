#include "sema/type_table.h"

#include <cstring>

namespace sema {

namespace {

// One field into the running hash: rotate, combine, multiply (each field's
// bits reach the high half, which the final avalanche folds down).
uint64_t Mix(uint64_t hash, uint64_t value)
{
	return (((hash << 5) | (hash >> 59)) ^ value) * 0x517cc1b727220a95ull;
}

uint64_t Bits(const void* pointer)
{
	return static_cast<uint64_t>(reinterpret_cast<uintptr_t>(pointer));
}

Type Key(TypeKind kind)
{
	Type key;
	std::memset(&key, 0, sizeof key);
	key.kind = kind;
	return key;
}

} // namespace

TypeTable::TypeTable(Arena& arena, bool plain_char_unsigned, target_model::Target target)
	: arena_(arena), target_(target), slots_(256), count_(0)
{
	fundamentals_[static_cast<unsigned>(FundamentalType::Char8T)] = nullptr;
	for (unsigned i = 0; i < static_cast<unsigned>(FundamentalType::Char8T); ++i)
	{
		Type key = Key(TypeKind::Fundamental);
		key.fundamental = static_cast<FundamentalType>(i);
		// Fundamental types never depend on template parameters.
		key.dependence = 1;
		key.plain_char_unsigned = plain_char_unsigned && key.fundamental == FundamentalType::Char;
		key.binary128 = key.fundamental == FundamentalType::Float128 ||
			key.fundamental == FundamentalType::GnuFloat128 ||
			((key.fundamental == FundamentalType::LongDouble || key.fundamental == FundamentalType::Float64x) &&
				target_model::data_layout(target_).long_double_format == target_model::ExtendedFloat::Binary128);
		fundamentals_[i] = intern(key);
	}
}

void TypeTable::enable_char8()
{
	const unsigned index = static_cast<unsigned>(FundamentalType::Char8T);
	if (fundamentals_[index] != nullptr)
		return;
	Type key = Key(TypeKind::Fundamental);
	key.fundamental = FundamentalType::Char8T;
	key.dependence = 1;
	fundamentals_[index] = intern(key);
}

__attribute__((always_inline)) inline uint32_t TypeTable::hash_of(const Type& type, const syntax::Expr* runtime_bound)
{
	// The byte fields nine bits apart: no byte-aligned layout, so no host
	// compiler reads them as one wide load, which could not be forwarded
	// from the byte stores callers just made building the key.
	uint64_t wide = static_cast<uint64_t>(type.kind) | static_cast<uint64_t>(type.cv) << 9 |
		static_cast<uint64_t>(type.function_cv) << 18 | static_cast<uint64_t>(type.ref) << 27 |
		static_cast<uint64_t>(type.variadic) << 36 | static_cast<uint64_t>(type.fundamental) << 45 |
		static_cast<uint64_t>(type.plain_char_unsigned) << 54;
	wide = Mix(wide, type.bound);
	wide = Mix(wide, Bits(type.element));
	wide = Mix(wide, Bits(type.owner));
	wide = Mix(wide, Bits(type.entity));
	if (runtime_bound != nullptr)
		wide = Mix(wide, Bits(runtime_bound));
	for (uint32_t i = 0; i < type.param_count; ++i)
		wide = Mix(wide, Bits(type.params[i]));
	// A final avalanche for the low bits the table indexes by.
	uint32_t hash = static_cast<uint32_t>(wide ^ (wide >> 32));
	hash ^= hash >> 16;
	hash *= 0x7feb352du;
	hash ^= hash >> 15;
	hash *= 0x846ca68bu;
	return hash ^ (hash >> 16);
}

__attribute__((always_inline)) inline bool TypeTable::same(const Type& a, const Type& b)
{
	if (a.kind != b.kind || a.cv != b.cv || a.function_cv != b.function_cv || a.ref != b.ref ||
		a.variadic != b.variadic || a.fundamental != b.fundamental || a.plain_char_unsigned != b.plain_char_unsigned ||
		a.bound != b.bound || a.element != b.element || a.owner != b.owner || a.entity != b.entity ||
		a.param_count != b.param_count)
		return false;
	if (a.kind == TypeKind::Array && a.runtime_bound != b.runtime_bound)
		return false;
	if (a.params == b.params)
		return true;
	for (uint32_t i = 0; i < a.param_count; ++i)
	{
		if (a.params[i] != b.params[i])
			return false;
	}
	return true;
}

void TypeTable::grow()
{
	cxc::support::ZeroedSlots<Slot> old(slots_.doubled_size());
	old.swap(slots_);
	const uint32_t mask = static_cast<uint32_t>(slots_.size() - 1);
	mask_ = mask;
	for (const Slot& slot : old)
	{
		if (slot.type == nullptr)
			continue;
		uint32_t index = slot.hash & mask;
		while (slots_[index].type != nullptr)
			index = (index + 1) & mask;
		slots_[index] = slot;
	}
}

const Type* TypeTable::intern(const Type& key)
{
	return intern_hashed(key, hash_of(key));
}

const Type* TypeTable::intern_array(const Type& key)
{
	// Runtime array identity includes the bound's syntax node. Salt only
	// this path, keeping the common hash for all other types.
	return key.runtime_bound != nullptr ? intern_hashed(key, hash_of(key, key.runtime_bound)) : intern(key);
}

const Type* TypeTable::intern_hashed(const Type& key, uint32_t hash)
{
	// Slots carry the hash, so a probe touches a type only on a hash match.
	++intern_requests_;
	const uint32_t mask = mask_;
	uint32_t index = hash & mask;
	++intern_probes_;
	while (slots_[index].type != nullptr)
	{
		if (slots_[index].hash == hash && same(*slots_[index].type, key))
		{
			++intern_hits_;
			return slots_[index].type;
		}
		index = (index + 1) & mask;
		++intern_probes_;
	}
	return insert(key, hash, index);
}

const Type* TypeTable::insert(const Type& key, uint32_t hash, uint32_t index)
{
	// A new type at the empty slot intern's probe ended at (apart, so that
	// a found type's path saves no registers for this one's work).
	Type* type = static_cast<Type*>(arena_.allocate(sizeof(Type), alignof(Type)));
	*type = key;
	type->target = target_;
	type->hash = hash;
	// A function derives from its result. A variably modified parameter
	// belongs to its own parameter declaration. Compute this derived bit
	// once per interned function, after the lookup.
	if (key.kind == TypeKind::Function)
		type->c_variably_modified = key.element != nullptr && key.element->c_variably_modified;
	if (key.param_count != 0)
		type->params = arena_.copy_array(key.params, key.param_count);
	type->unqualified = type;
	type->canonical = type;
	slots_[index] = Slot{ hash, type };
	if (++count_ * 2 > slots_.size())
		grow();
	// Both refer only to already interned (or equal) types, so the table
	// can be searched again; the recursion follows the type's structure.
	if (key.cv != 0)
	{
		Type bare = *type;
		bare.cv = 0;
		type->unqualified = intern(bare);
	}
	type->canonical = canonical_of(*type);
	return type;
}

const Type* TypeTable::canonical_of(const Type& type)
{
	Type key = type;
	bool changed = false;
	if ((type.kind == TypeKind::TemplateParameter || type.kind == TypeKind::TemplateTemplateParameter) &&
		type.entity != nullptr)
	{
		// A template parameter is canonically its position (14.5.6.1): the
		// positional entity every declaration's parameter there shares.
		const TemplateParameterEntity* parameter = static_cast<const TemplateParameterEntity*>(type.entity);
		if (parameter->canonical == nullptr || parameter->canonical == parameter)
			return &type;
		key.entity = parameter->canonical;
		return intern(key);
	}
	if (type.element != nullptr && type.element->canonical != type.element)
	{
		key.element = type.element->canonical;
		changed = true;
	}
	if (type.owner != nullptr && type.owner->canonical != type.owner)
	{
		key.owner = type.owner->canonical;
		changed = true;
	}
	if (type.kind == TypeKind::Pack && type.param_count != 0)
	{
		// A pack's elements are template arguments: canonical, unadjusted.
		const size_t base = scratch_.size();
		for (uint32_t i = 0; i < type.param_count; ++i)
		{
			changed = changed || type.params[i]->canonical != type.params[i];
			scratch_.push_back(type.params[i]->canonical);
		}
		const Type* result = &type;
		if (changed)
		{
			key.params = scratch_.data() + base;
			result = intern(key);
		}
		scratch_.resize(base);
		return result;
	}
	if (type.kind == TypeKind::Function && type.param_count != 0)
	{
		// Nested interning may grow the scratch vector, so it is indexed
		// until the key is complete; intern() copies the parameters before
		// it recurses.
		const size_t base = scratch_.size();
		for (uint32_t i = 0; i < type.param_count; ++i)
		{
			const Type* adjusted = adjusted_parameter(type.params[i]);
			changed = changed || adjusted != type.params[i];
			scratch_.push_back(adjusted);
		}
		const Type* result = &type;
		if (changed)
		{
			key.params = scratch_.data() + base;
			result = intern(key);
		}
		scratch_.resize(base);
		return result;
	}
	if (!changed)
		return &type;
	return key.kind == TypeKind::Array ? intern_array(key) : intern(key);
}

const Type* TypeTable::adjusted_parameter(const Type* type)
{
	const Type* canonical = type->canonical;
	if (canonical->kind == TypeKind::Array)
		return pointer(canonical->element);
	if (canonical->kind == TypeKind::Function)
		return pointer(canonical);
	return canonical->unqualified;
}

const Type* TypeTable::qualified_anew(const Type* type, uint8_t cv)
{
	switch (type->kind)
	{
	case TypeKind::Array:
		if (type->c_array_star())
			return c_array_star(qualified(type->element, cv));
		return array(
			qualified(type->element, cv), type->bound, type->owner, type->runtime_bound, type->zero_length_array());
	case TypeKind::LValueReference:
	case TypeKind::RValueReference:
	case TypeKind::Function:
	case TypeKind::Value:
	case TypeKind::Pack:
	case TypeKind::Expansion:
		return type;
	default:
		break;
	}
	Type key = *type;
	key.cv = static_cast<uint8_t>(type->cv | cv);
	return intern(key);
}

const Type* TypeTable::c_typeof_unqualified(const Type* type)
{
	if (type->kind != TypeKind::Array)
		return type->unqualified;

	// The ordinary qualifiers of an array are carried by its elements.
	// An array cannot itself be atomic, even if its elements are atomic.
	// Memoize shared nested array types to keep the total work linear in
	// the number of array types examined across a translation unit.
	const size_t base = scratch_.size();
	while (type->kind == TypeKind::Array)
	{
		const Type* const* known = c_unqualified_arrays_.find(type);
		if (known != nullptr)
		{
			type = *known;
			break;
		}
		scratch_.push_back(type);
		type = type->element;
	}
	if (type->kind != TypeKind::Array && (type->cv & ~kAtomic) != 0)
		type = qualified(type->unqualified, type->cv & kAtomic);
	while (scratch_.size() != base)
	{
		const Type* original = scratch_.back();
		scratch_.pop_back();
		if (type == original->element)
			type = original;
		else if (original->c_array_star())
			type = c_array_star(type);
		else
			type = array(
				type, original->bound, original->owner, original->runtime_bound, original->zero_length_array());
		c_unqualified_arrays_.insert(original, type);
	}
	return type;
}

const Type* TypeTable::pointer(const Type* pointee)
{
	Type key = Key(TypeKind::Pointer);
	key.element = pointee;
	key.c_variably_modified = pointee->c_variably_modified;
	return intern(key);
}

const Type* TypeTable::reference(const Type* referee, bool rvalue)
{
	if (referee->is_reference())
	{
		rvalue = rvalue && referee->kind == TypeKind::RValueReference;
		referee = referee->element;
	}
	Type key = Key(rvalue ? TypeKind::RValueReference : TypeKind::LValueReference);
	key.element = referee;
	return intern(key);
}

const Type* TypeTable::member_pointer(const Type* owner, const Type* member)
{
	Type key = Key(TypeKind::MemberPointer);
	key.owner = owner;
	key.element = member;
	return intern(key);
}

const Type* TypeTable::array(const Type* element, uint64_t bound, const Type* dependent_bound,
	const syntax::Expr* runtime_bound, bool zero_length)
{
	Type key = Key(TypeKind::Array);
	key.element = element;
	key.bound = bound;
	key.function_cv = zero_length;
	key.owner = dependent_bound;
	key.runtime_bound = runtime_bound;
	key.c_variably_modified = runtime_bound != nullptr || element->c_variably_modified;
	key.c_runtime_size = runtime_bound != nullptr || (key.has_array_bound() && element->runtime_array());
	return intern_array(key);
}

const Type* TypeTable::c_array_star(const Type* element)
{
	Type key = Key(TypeKind::Array);
	key.element = element;
	key.function_cv = 2;
	key.c_variably_modified = true;
	key.c_runtime_size = true;
	return intern_array(key);
}

const Type* TypeTable::vector(const Type* lane, uint64_t lanes, const Type* dependent_size, bool bytes, bool extended)
{
	Type key = Key(TypeKind::Vector);
	key.element = lane;
	key.bound = lanes;
	key.owner = dependent_size;
	key.variadic = dependent_size != nullptr && bytes;
	key.function_cv = extended ? 1 : 0;
	return intern(key);
}

const Type* TypeTable::block_pointer(const Type* function)
{
	Type key = Key(TypeKind::BlockPointer);
	key.element = function;
	return intern(key);
}

const Type* TypeTable::mode(const Type* element, FundamentalType target, bool complex_mode)
{
	Type key = Key(TypeKind::Mode);
	key.element = element;
	key.fundamental = target;
	key.bound = complex_mode ? 1 : 0;
	// Only unresolved template types use this node. The ordinary
	// dependence query needs no new walk or kind test.
	key.dependence = 2;
	return intern(key);
}

const Type* TypeTable::complex(const Type* element)
{
	Type key = Key(TypeKind::Complex);
	key.element = element;
	return intern(key);
}

const Type* TypeTable::bit_int(unsigned width, bool is_unsigned)
{
	Type key = Key(TypeKind::BitInt);
	key.bound = width;
	key.fundamental = is_unsigned ? FundamentalType::UnsignedInt : FundamentalType::Int;
	key.dependence = 1;
	return intern(key);
}

const Type* TypeTable::function(const Type* result, const Type* const* params, uint32_t count, bool variadic,
	uint8_t cv, RefQualifier ref, const Type* exception)
{
	Type key = Key(TypeKind::Function);
	key.element = result;
	key.params = params;
	key.param_count = count;
	key.variadic = variadic;
	key.function_cv = cv;
	key.ref = ref;
	key.owner = exception != nullptr && exception->kind == TypeKind::Value && exception->bound == 0 ? nullptr
																									: exception;
	return intern(key);
}

const Type* TypeTable::c_unprototyped(const Type* function)
{
	Type key = *function;
	key.bound = 1;
	return intern(key);
}

const Type* TypeTable::find_function(
	const Type* result, const Type* const* params, uint32_t count, bool variadic, uint8_t cv, RefQualifier ref) const
{
	Type key = Key(TypeKind::Function);
	key.element = result;
	key.params = params;
	key.param_count = count;
	key.variadic = variadic;
	key.function_cv = cv;
	key.ref = ref;
	const uint32_t hash = hash_of(key);
	const uint32_t mask = mask_;
	for (uint32_t index = hash & mask; slots_[index].type != nullptr; index = (index + 1) & mask)
	{
		if (slots_[index].hash == hash && same(*slots_[index].type, key))
			return slots_[index].type;
	}
	return nullptr;
}

const Type* TypeTable::transparent_union(const Type* type)
{
	Type key = *type;
	key.function_cv = 1;
	return intern(key);
}

const Type* TypeTable::named(TypeKind kind, Entity* entity)
{
	Type key = Key(kind);
	key.entity = entity;
	return intern(key);
}

const Type* TypeTable::value(const Type* type, uint64_t bits)
{
	Type key = Key(TypeKind::Value);
	key.element = type;
	key.bound = bits;
	return intern(key);
}

const Type* TypeTable::aggregate_value(
	const Type* type, const Type* const* elements, uint32_t count, uint32_t active_member)
{
	Type key = Key(TypeKind::Value);
	key.element = type;
	key.bound = active_member;
	key.params = count != 0 ? elements : nullptr;
	key.param_count = count;
	return intern(key);
}

const Type* TypeTable::address(const Type* type, Entity* entity)
{
	Type key = Key(TypeKind::Value);
	key.element = type;
	key.entity = entity;
	return intern(key);
}

bool UnionSelection::operator==(const UnionSelection& other) const
{
	return outer == other.outer && member == other.member && offset == other.offset;
}

size_t TypeTable::UnionSelectionHash::operator()(const UnionSelection& selection) const
{
	return Mix(Mix(Bits(selection.outer), Bits(selection.member)), static_cast<uint64_t>(selection.offset));
}

const UnionSelection* TypeTable::union_selection(const UnionSelection* outer, const DataMember* member, int64_t offset)
{
	const UnionSelection selection{ outer, member, offset };
	if (const UnionSelection* const* found = union_selections_.find(selection))
		return *found;
	UnionSelection* stored = arena_.allocate_array<UnionSelection>(1);
	*stored = selection;
	union_selections_.insert(selection, stored);
	return stored;
}

bool SubobjectAddress::operator==(const SubobjectAddress& other) const
{
	return referent == other.referent && variant == other.variant && offset == other.offset &&
		one_past == other.one_past && storage == other.storage;
}

size_t TypeTable::SubobjectAddressHash::operator()(const SubobjectAddress& address) const
{
	return Mix(Mix(Mix(Bits(address.referent), Bits(address.variant)), static_cast<uint64_t>(address.offset)),
		Bits(address.storage) ^ address.one_past);
}

const Type* TypeTable::subobject_address(const Type* type, Entity* entity, const SubobjectAddress& address)
{
	const SubobjectAddress* const* found = subobject_addresses_.find(address);
	const SubobjectAddress* designated = found != nullptr ? *found : nullptr;
	if (designated == nullptr)
	{
		SubobjectAddress* stored = arena_.allocate_array<SubobjectAddress>(1);
		*stored = address;
		subobject_addresses_.insert(address, stored);
		designated = stored;
	}
	Type key = Key(TypeKind::Value);
	key.element = type;
	key.entity = entity;
	key.bound = Bits(designated);
	return intern(key);
}

const Type* TypeTable::pack(const Type* const* elements, uint32_t count)
{
	Type key = Key(TypeKind::Pack);
	key.params = elements;
	key.param_count = count;
	return intern(key);
}

const Type* TypeTable::expansion(const Type* pattern)
{
	Type key = Key(TypeKind::Expansion);
	key.element = pattern;
	return intern(key);
}

const Type* TypeTable::bound_pack(const Type* pack, Entity* parameter, uint32_t level)
{
	Type key = Key(TypeKind::BoundPack);
	key.element = pack;
	key.entity = parameter;
	key.bound = level;
	return intern(key);
}

} // namespace sema
