#include <algorithm>

#include "lowir/builder.h"
#include "opt/loops.h"
#include "opt/passes.h"
#include "opt/scalar_fold.h"
#include "support/flat_map.h"

namespace opt {

using namespace lowir;

namespace {

// The object an address names: a slot or global plus a constant offset,
// or unknown (base kind None).
struct AddressFacts
{
	ValueKind base = ValueKind::None;
	uint32_t index = 0;
	int64_t offset = 0;
};

// A location: a slot or global and a constant offset when known, else the
// address value itself; and the access type.
struct Key
{
	ValueKind kind;
	uint32_t index;
	int64_t offset;
	uint64_t type;

	bool operator==(const Key& o) const
	{
		return kind == o.kind && index == o.index && offset == o.offset && type == o.type;
	}
};

struct KeyHash
{
	size_t operator()(const Key& k) const
	{
		return (static_cast<size_t>(k.index) * 0x9e3779b97f4a7c15ull) ^ (static_cast<size_t>(k.kind) << 3) ^
			static_cast<size_t>(k.type * 0x100000001b3ull) ^ static_cast<size_t>(k.offset * 0x2545f4914f6cdd1dull);
	}
};

struct Known
{
	Value value;
	uint32_t generation;
	bool typed;   // from an IF_TYPED access
	bool written; // from a store, or copied from one (not from a load)
	Type type;
	AddressFacts at; // the address's facts (fixed during the walk)
	uint64_t bytes;  // storage_bytes(type)
};

// A store of an integer (or null pointer) zero.
bool stores_zero(const FunctionBody& body, const Instruction& store)
{
	const Value v = store.ops[0];
	return (store.type.is_pointer() || (store.type.is_integer() && store.type.kind() != TypeKind::I128)) &&
		v.is(ValueKind::Integer) && body.literals[v.index].low == 0 && body.literals[v.index].high == 0;
}

// An EH region's start or end (a try or cleanup record pushed or popped):
// it writes no memory the program reads, and a handler block starts the
// walk knowing nothing.
bool region_marker(Opcode op)
{
	return op == Opcode::EhTry || op == Opcode::EhCleanup || op == Opcode::EhEnd;
}

bool typed_apart(bool typed_a, Type a, bool typed_b, Type b)
{
	return typed_a && typed_b && typed_types_apart(a, b);
}

// Bytes [start, end) of a slot, global or opaque pointer base known to
// read zero (zeroinit, zero literal stores).
struct ZeroRange
{
	AddressFacts base; // offset unused
	int64_t start, end;
};

// The other scalar type of an integer or pointer type's width with the
// same bits (signed and unsigned integers, a pointer and i64); the type
// itself when none.
Type same_width_twin(Type t, Type pointer)
{
	switch (t.kind())
	{
	case TypeKind::I8:
		return Type::scalar(TypeKind::U8);
	case TypeKind::U8:
		return Type::scalar(TypeKind::I8);
	case TypeKind::I16:
		return Type::scalar(TypeKind::U16);
	case TypeKind::U16:
		return Type::scalar(TypeKind::I16);
	case TypeKind::I32:
		return Type::scalar(TypeKind::U32);
	case TypeKind::U32:
		return Type::scalar(TypeKind::I32);
	case TypeKind::I64:
		return pointer.pointer_bytes() == 8 ? pointer : t;
	case TypeKind::Ptr:
		return Type::scalar(pointer.pointer_bytes() == 4 ? TypeKind::I32 : TypeKind::I64);
	default:
		return t;
	}
}

uint64_t type_key(Type t)
{
	uint64_t bits;
	__builtin_memcpy(&bits, &t, sizeof bits);
	return bits;
}

// One stored value of a range the facts tile (MemoryForwarding::tile_parts):
// its offset from the range's start, its type and the value.
struct MovedPart
{
	uint64_t offset;
	Type type;
	Value value;
	bool written;
};

// Memory contents known at each point of a dominator-tree walk: the value a
// nonvolatile load read or a store wrote, by address and type, and the
// byte ranges known zero (an integer or pointer load there reads 0; a
// store of what the location holds goes). A block
// inherits its immediate dominator's facts only when that is its only
// predecessor; any write that may alias a fact ends it (distinct slots and
// globals, and disjoint constant ranges of one, do not alias; a slot whose
// address never escapes is not reached through an unknown pointer).
class MemoryForwarding
{
public:
	explicit MemoryForwarding(FunctionContext& context) : c_(context), body_(context.body), cfg_(context.cfg)
	{
		result_bytes_ = exclusive_result_bytes(c_.program, c_.symbol);
	}

	// The containers, kept across runs for their capacity (run() clears
	// or assigns each; diamond_join's marks are compared with an epoch the
	// pool keeps rising, so earlier runs' marks never match).
	struct Pool;
	void exchange(Pool& pool);
	bool run();

private:
	AddressFacts facts_of(Value address) const;
	// Whether two accesses may overlap. Answered here when the bases settle
	// it: one object, distinct slots and globals, or an unknown pointer,
	// which reaches no private slot and no allocation that never left.
	bool may_alias(const AddressFacts& a, uint64_t a_bytes, const AddressFacts& b, uint64_t b_bytes) const
	{
		const bool ka = a.base != ValueKind::None, kb = b.base != ValueKind::None;
		if (ka && kb)
		{
			if (a.base == b.base && a.index == b.index)
				return a.offset < b.offset + static_cast<int64_t>(b_bytes) &&
					b.offset < a.offset + static_cast<int64_t>(a_bytes);
			return (a.base == ValueKind::Temp || b.base == ValueKind::Temp) &&
				pointer_may_alias(a, a_bytes, b, b_bytes);
		}
		if (ka && ((a.base == ValueKind::Slot && !escaped_[a.index]) || private_allocation(a)))
			return false;
		if (kb && ((b.base == ValueKind::Slot && !escaped_[b.index]) || private_allocation(b)))
			return false;
		return true;
	}
	bool pointer_may_alias(const AddressFacts& a, uint64_t a_bytes, const AddressFacts& b, uint64_t b_bytes) const;
	bool sealed_global(const AddressFacts& f) const;
	void open_global(const AddressFacts& f);
	void open_operand(const Value& v);
	bool fields_apart(const AddressFacts& a, uint64_t a_bytes, const AddressFacts& b, uint64_t b_bytes) const;
	Value object_of(const AddressFacts& f) const;
	TempId allocation_of(const AddressFacts& f) const;
	bool private_allocation(const AddressFacts& f) const;
	bool result_apart(const AddressFacts& result, uint64_t bytes, const AddressFacts& other) const
	{
		return exclusive_result_apart(result_bytes_, Value::make(result.base, result.index), result.offset, bytes,
			Value::make(other.base, other.index), body_.parameter_count);
	}
	bool names_errno(const AddressFacts& address) const;
	void forget_errno();
	void invalidate(Value address, uint64_t bytes, const Instruction* writer = nullptr);
	void invalidate_all()
	{
		generation_ = ++clock_;
		live_.clear();
		zeros_.clear();
	}
	bool known_zero(Value address, uint64_t bytes) const;
	bool known_zero(const AddressFacts& at, uint64_t bytes) const;
	Value previous_field(const Instruction& cut);
	Value float_bits(const Instruction& load, const AddressFacts& at);
	void note_zero(Value address, uint64_t bytes, uint32_t offset = 0);
	void remember_extension(const Instruction& store);
	Value packed_literal(const Instruction& load, const AddressFacts& at);
	void remember(Value address, Type type, Value value, bool typed);
	void remember_at(const AddressFacts& f, const Key& key, Type type, Value value, bool typed, bool written);
	void copy_facts(const Instruction& copy);
	bool reuse_call(const Instruction& call);
	void note_call_write(Value destination, uint64_t bytes);
	void process(BlockId block);
	InstId known_copy(BlockId block, InstId prev, InstId id);
	size_t tile_parts(const AddressFacts& at, uint64_t bytes, bool floats, MovedPart* parts) const;
	InstId field_copy(BlockId block, InstId prev, InstId id);
	InstId moved_load(BlockId block, InstId prev, InstId id, const AddressFacts& at);
	bool absorb_zero_store(BlockId block, InstId prev, InstId id, Instruction& zero);
	InstId store_parts(BlockId block, InstId after, Value dst, const MovedPart* parts, size_t count, uint32_t location);
	void drop_unread_writes();
	void drop_overwritten_stores();
	bool may_read_slot(const Instruction& inst, uint32_t slot, uint64_t bytes) const;
	bool may_write_slot(const Instruction& inst, uint32_t slot, uint64_t bytes) const;
	bool overwrites_slot(const Instruction& inst, uint32_t slot, uint64_t bytes) const;
	bool slot_dead_from(BlockId start, uint32_t slot, uint64_t bytes) const;
	void sink_slot_stores();
	bool diamond_join(BlockId block);
	void replay_arms();
	void escapes();
	bool passes_slot(const Instruction& call, uint32_t slot) const;
	void forget_passed(const Instruction& call);
	void drop_self_pointers();
	Value value_at_end(BlockId block, Value address, Type type, bool typed = false);
	Value value_at_end(BlockId block, const Key& key, const AddressFacts& want, Type type, bool typed);
	bool may_clobber(const Instruction& inst, const Key& key, const AddressFacts& want, Type type, bool typed) const;
	void phi_loads();
	bool phi_load(BlockId block, InstId prev, InstId id, InstId phi_id);
	bool pre_load(BlockId block, InstId prev, InstId id);
	bool chain_load(BlockId block, InstId prev, InstId id);
	Value append_before_jump(BlockId block, Instruction copy, BlockId join = kNoId);
	// pre_load's instructions for the edge from a predecessor that branches
	// two ways to a join, in order: place_edge_loads gives each edge its own
	// block once phi_loads is over (the CFG stays as built until then).
	struct EdgeLoad
	{
		BlockId pred, join;
		InstId inst;
	};
	std::vector<EdgeLoad> edge_loads_;
	void place_edge_loads();
	void replace_with_phi(BlockId block, InstId prev, InstId id, const std::vector<Value>& pairs);
	void place_phi(BlockId block, TempId result, Type type, const std::vector<Value>& pairs);
	// phi_loads' per-block instruction lists, built on first use.
	// (Each block's (start, size) in list_arena_; size 0: not built.)
	std::pair<uint32_t, uint32_t> block_list(BlockId block);
	std::vector<std::pair<uint32_t, uint32_t>> lists_;
	std::vector<InstId> list_arena_;
	// phi_loads' per-block memory effects (kWrites* bits), built on first
	// use; a rewrite adds no writer, so they hold for the pass.
	uint8_t block_writes(BlockId block);
	std::vector<uint8_t> writes_;
	// phi_loads' per-block loop header above a block's chain of single
	// predecessors (chain_load; 0: not built, 1: none, else header + 2).
	BlockId chain_header(BlockId block);
	std::vector<uint32_t> headers_;
	Key key_of(Value address, Type type) const { return key_of(facts_of(address), address, type); }
	static Key key_of(const AddressFacts& f, Value address, Type type)
	{
		if (f.base != ValueKind::None)
			return Key{ f.base, f.index, f.offset, type_key(type) };
		return Key{ address.kind, address.index, 0, type_key(type) };
	}

	FunctionContext& c_;
	FunctionBody& body_;
	Cfg& cfg_;
	uint64_t result_bytes_ = 0; // explicitly exclusive first-parameter result storage
	NameId errno_name_ = kNoId; // resolved on the first relevant library call
	NameId darwin_errno_name_ = 0;
	std::vector<AddressFacts> address_;                   // per temp
	mutable std::vector<Strided> strided_;                // per temp once asked (known: base set)
	mutable std::vector<Value> object_;                   // per temp once asked: the slot or global it stays in
	mutable std::vector<uint8_t> object_asked_;           // per temp: object_ holds the answer
	std::vector<uint8_t> escaped_;                        // per slot: address leaves the analysis
	std::vector<SymbolId> opened_;                        // sealed globals whose address this body reads as a value
	std::vector<uint8_t> passed_;                         // per slot: address an unkept call argument (empty: none)
	bool any_passed_ = false;                             // some slot is passed_
	std::vector<std::pair<BlockId, InstId>> self_stores_; // stores of a slot's address into itself
	std::vector<TempId> allocation_;                      // per temp: the allocation it points into
	std::vector<uint8_t> allocation_left_;                // per temp: the allocation's address leaves
	// A location's fact; generation 0 marks none (entries are reset in
	// place rather than erased). A location keeps its entry of facts_.
	struct Fact
	{
		Key key;
		Known known;
	};
	Known* find(const Key& key)
	{
		const uint32_t* at = index_.find(key);
		return at != nullptr ? &facts_[*at].known : nullptr;
	}
	FlatMap<Key, uint32_t, KeyHash> index_; // location -> its entry of facts_
	std::vector<Fact> facts_;
	std::vector<std::pair<uint32_t, Known>> undo_; // (entry, previous fact; generation 0: absent)
	std::vector<uint32_t> live_;                   // entries inserted in the current generation chain
	std::vector<ZeroRange> zeros_;                 // known zero bytes at the current point
	std::vector<ZeroRange> zeros_scratch_;         // invalidate's next zeros_
	// The walk's saved live_ and zeros_ (each frame's from its offsets on).
	std::vector<uint32_t> saved_live_;
	std::vector<ZeroRange> saved_zeros_;
	uint32_t generation_ = 1;
	uint32_t clock_ = 1;
	std::vector<Value> repl_;
	std::vector<BlockId> store_blocks_; // blocks with at least two ordinary stores
	std::vector<BlockId> arms_;         // diamond_join's blocks between the dominator and the join
	std::vector<uint32_t> arm_mark_;    // per block: arm_epoch_ when in arms_
	uint32_t arm_epoch_ = 0;
	// Bounded, block-local value numbering for repeatable scalar calls.
	// Memory effects alone do not promise repeatability (for example IO).
	struct RepeatedCall
	{
		uint64_t hash, epoch;
		SignatureId signature;
		Type type;
		unsigned arguments;
		Value operands[5]; // callee and at most four direct arguments
		TempId result;
	};
	RepeatedCall calls_[16];
	unsigned call_count_ = 0, call_next_ = 0;
	uint64_t call_epoch_ = 1;
	bool call_has_reads_ = false;
	bool result_escape_checked_ = false;
	bool result_escaped_ = true;
	bool changed_ = false;
	bool replaced_ = false; // some repl_ entry is set
	// Use counts of the temps, counted when moved_load first asks in a run
	// and kept by its own rewrites (the walk's other edits change no count
	// of a load it has not reached).
	std::vector<uint32_t> uses_;
	bool uses_counted_ = false;
};

struct MemoryForwarding::Pool
{
	std::vector<AddressFacts> address;
	std::vector<uint8_t> escaped, passed;
	std::vector<TempId> allocation;
	std::vector<uint8_t> allocation_left;
	FlatMap<Key, uint32_t, KeyHash> index;
	std::vector<Fact> facts;
	std::vector<std::pair<uint32_t, Known>> undo;
	std::vector<uint32_t> live, saved_live, arm_mark;
	std::vector<ZeroRange> zeros, zeros_scratch, saved_zeros;
	std::vector<Value> repl;
	std::vector<BlockId> arms, store_blocks;
	uint32_t arm_epoch = 0;
	std::vector<std::pair<uint32_t, uint32_t>> lists;
	std::vector<InstId> list_arena;
	std::vector<uint8_t> writes;
	std::vector<uint32_t> headers;
};

void MemoryForwarding::exchange(Pool& pool)
{
	address_.swap(pool.address);
	escaped_.swap(pool.escaped);
	passed_.swap(pool.passed);
	allocation_.swap(pool.allocation);
	allocation_left_.swap(pool.allocation_left);
	index_.swap(pool.index);
	facts_.swap(pool.facts);
	undo_.swap(pool.undo);
	live_.swap(pool.live);
	saved_live_.swap(pool.saved_live);
	arm_mark_.swap(pool.arm_mark);
	zeros_.swap(pool.zeros);
	zeros_scratch_.swap(pool.zeros_scratch);
	saved_zeros_.swap(pool.saved_zeros);
	repl_.swap(pool.repl);
	arms_.swap(pool.arms);
	store_blocks_.swap(pool.store_blocks);
	std::swap(arm_epoch_, pool.arm_epoch);
	lists_.swap(pool.lists);
	list_arena_.swap(pool.list_arena);
	writes_.swap(pool.writes);
	headers_.swap(pool.headers);
}

// A slot or global, a constant offset into it; or, for an address not
// known to be one, the pointer temporary it steps from by a constant (an
// opaque base: `this` and its fields).
// The allocation call whose result an address steps from, or kNoId.
TempId MemoryForwarding::allocation_of(const AddressFacts& f) const
{
	return f.base == ValueKind::Temp && f.index < allocation_.size() ? allocation_[f.index] : kNoId;
}

bool MemoryForwarding::private_allocation(const AddressFacts& f) const
{
	const TempId fresh = allocation_of(f);
	return fresh != kNoId && allocation_left_[fresh] == 0;
}

AddressFacts MemoryForwarding::facts_of(Value v) const
{
	AddressFacts f;
	if (v.is(ValueKind::Slot) || v.is(ValueKind::Symbol))
	{
		f.base = v.kind;
		f.index = v.index;
		return f;
	}
	if (v.is(ValueKind::Temp) && v.index < address_.size())
	{
		if (address_[v.index].base != ValueKind::None || !body_.temps[v.index].type.is_pointer())
			return address_[v.index];
		f.base = ValueKind::Temp;
		f.index = v.index;
	}
	return f;
}

// Different fields of an array's elements, through different pointers.
bool MemoryForwarding::fields_apart(
	const AddressFacts& a, uint64_t a_bytes, const AddressFacts& b, uint64_t b_bytes) const
{
	if (strided_.size() < body_.temps.size())
		strided_.resize(body_.temps.size());
	const auto of = [&](const AddressFacts& f) {
		if (strided_[f.index].base.is(ValueKind::None))
			strided_[f.index] = strided_address(body_, Value::temp(f.index));
		Strided out = strided_[f.index];
		out.offset += f.offset;
		return out;
	};
	return strided_apart(of(a), a_bytes, of(b), b_bytes);
}

// The slot or global a known address stays in (address_object for a
// pointer temporary: one that walks an array is in that array), or none.
Value MemoryForwarding::object_of(const AddressFacts& f) const
{
	if (f.base == ValueKind::Slot)
		return Value::slot(f.index);
	if (f.base == ValueKind::Symbol)
		return Value::symbol(f.index);
	if (object_asked_.size() < body_.temps.size())
	{
		object_asked_.resize(body_.temps.size(), 0);
		object_.resize(body_.temps.size(), Value::none());
	}
	if (!object_asked_[f.index])
	{
		object_asked_[f.index] = 1;
		object_[f.index] = address_object(body_, Value::temp(f.index));
	}
	return object_[f.index];
}

// Whether the address is in a global that only its name reaches, in this
// body too: a sealed global (find_sealed_globals) whose address no
// instruction here reads as a value (a later pass may have made one: a
// choice between two addresses, an index by a variable).
bool MemoryForwarding::sealed_global(const AddressFacts& f) const
{
	return f.base == ValueKind::Symbol && c_.sealed != nullptr && f.index < c_.sealed->size() &&
		(*c_.sealed)[f.index] != 0 && std::find(opened_.begin(), opened_.end(), f.index) == opened_.end();
}

void MemoryForwarding::open_global(const AddressFacts& f)
{
	if (sealed_global(f))
		opened_.push_back(f.index);
}

// The same for an operand that an instruction reads as a value.
void MemoryForwarding::open_operand(const Value& v)
{
	SymbolId s;
	if (v.is(ValueKind::Symbol))
		s = v.index;
	else if (v.is(ValueKind::Temp) && address_[v.index].base == ValueKind::Symbol)
		s = address_[v.index].index;
	else
		return;
	if (s < c_.sealed->size() && (*c_.sealed)[s] != 0 && std::find(opened_.begin(), opened_.end(), s) == opened_.end())
		opened_.push_back(s);
}

// may_alias for two known addresses of different objects, at least one
// stepped from a pointer temporary: a pointer base may point anywhere but
// into a private slot or a sealed global, and one that stays in a slot or
// global is in no other.
bool MemoryForwarding::pointer_may_alias(
	const AddressFacts& a, uint64_t a_bytes, const AddressFacts& b, uint64_t b_bytes) const
{
	if ((a.base == ValueKind::Slot && !escaped_[a.index]) || (b.base == ValueKind::Slot && !escaped_[b.index]))
		return false;
	if ((b.base == ValueKind::Temp && sealed_global(a)) || (a.base == ValueKind::Temp && sealed_global(b)))
		return false;
	const Value in_a = object_of(a);
	if (!in_a.is(ValueKind::None))
	{
		const Value in_b = object_of(b);
		if (!in_b.is(ValueKind::None) && !(in_a == in_b))
			return false;
	}
	// A parameter held its value before this frame existed: it points into
	// no slot, escaped or not.
	if ((a.base == ValueKind::Slot && b.base == ValueKind::Temp && b.index < body_.parameter_count) ||
		(b.base == ValueKind::Slot && a.base == ValueKind::Temp && a.index < body_.parameter_count))
		return false;
	// Explicit result storage is disjoint from other incoming objects.
	// Unknown loaded/call-produced pointers may be derived from it.
	if (result_apart(a, a_bytes, b) || result_apart(b, b_bytes, a))
		return false;
	if (a.base == ValueKind::Temp && b.base == ValueKind::Temp && fields_apart(a, a_bytes, b, b_bytes))
		return false;
	// New storage is no slot, no global, no other allocation and nothing a
	// parameter reaches; what never leaves is reached by nothing else.
	const TempId fa = allocation_of(a), fb = allocation_of(b);
	if (fa == fb)
		return true;
	if (fa != kNoId && fb != kNoId)
		return false;
	const TempId fresh = fa != kNoId ? fa : fb;
	const AddressFacts& other = fa != kNoId ? b : a;
	return other.base == ValueKind::Temp && other.index >= body_.parameter_count && allocation_left_[fresh] != 0;
}

bool MemoryForwarding::names_errno(const AddressFacts& address) const
{
	if (address.base != ValueKind::Symbol || (errno_name_ == 0 && darwin_errno_name_ == 0))
		return false;
	const Symbol& symbol = c_.program.symbols[address.index];
	const NameId name = symbol.metadata.object != 0 ? symbol.metadata.object : symbol.name;
	return symbol.metadata.binding != ir_model::SBM_INTERNAL && (name == errno_name_ || name == darwin_errno_name_);
}

// Allocation and library math calls may change the error number. It can
// be named directly or reached through an opaque pointer. The latter can
// also read the unsigned view or the representation bytes of that int.
void MemoryForwarding::forget_errno()
{
	if (live_.empty() && zeros_.empty())
		return;
	if (errno_name_ == kNoId)
	{
		errno_name_ = c_.program.names.find("errno", 5);
		if (target_model::is_darwin(c_.program.target))
			darwin_errno_name_ = c_.program.names.find("_errno", 6);
	}
	size_t kept = 0;
	for (size_t k = 0; k < live_.size(); ++k)
	{
		Known& found = facts_[live_[k]].known;
		if (found.generation != generation_)
			continue;
		const bool may_point_to_errno = found.at.base == ValueKind::Temp && found.bytes <= 4 &&
			(!found.typed || found.type.kind() == TypeKind::I32 || found.type.kind() == TypeKind::U32) &&
			allocation_of(found.at) == kNoId &&
			!(found.at.index < body_.parameter_count &&
				inside_larger_object(c_.program, c_.symbol, found.at.index, found.at.offset, found.bytes));
		if (may_point_to_errno || names_errno(found.at))
		{
			undo_.push_back(std::make_pair(live_[k], found));
			found.generation = 0;
			continue;
		}
		live_[kept++] = live_[k];
	}
	live_.resize(kept);
	zeros_.erase(std::remove_if(zeros_.begin(), zeros_.end(),
					 [&](const ZeroRange& r) {
						 return (r.base.base == ValueKind::Temp && allocation_of(r.base) == kNoId) ||
							 names_errno(r.base);
					 }),
		zeros_.end());
}

// Facts a write may alias lapse in place (their previous state on the
// undo list); the others stay as they are. O(live facts).
void MemoryForwarding::invalidate(Value address, uint64_t bytes, const Instruction* writer)
{
	const AddressFacts w = facts_of(address);
	const bool typed = writer != nullptr && (writer->flags & IF_TYPED) != 0;
	size_t kept = 0;
	for (size_t k = 0; k < live_.size(); ++k)
	{
		Known& found = facts_[live_[k]].known;
		if (found.generation != generation_)
			continue;
		const AddressFacts& f = found.at;
		// (Typed apart: only the same base and offset may still be one
		// object, a union's members.)
		const bool apart = typed && typed_apart(true, writer->type, found.typed, found.type) &&
			!(w.base != ValueKind::None && w.base == f.base && w.index == f.index);
		if (!apart && may_alias(w, bytes, f, found.bytes))
		{
			undo_.push_back(std::make_pair(live_[k], found));
			found.generation = 0;
			continue;
		}
		live_[kept++] = live_[k];
	}
	live_.resize(kept);
	if (zeros_.empty())
		return;
	// A zero range keeps the bytes on either side of a write within its
	// own base; any other aliasing write ends it.
	std::vector<ZeroRange>& zeros = zeros_scratch_;
	zeros.clear();
	for (const ZeroRange& r : zeros_)
	{
		AddressFacts rf = r.base;
		rf.offset = r.start;
		if (!may_alias(w, bytes, rf, static_cast<uint64_t>(r.end - r.start)))
			zeros.push_back(r);
		else if (w.base == r.base.base && w.index == r.base.index && bytes < (static_cast<uint64_t>(1) << 32))
		{
			const int64_t end = w.offset + static_cast<int64_t>(bytes);
			if (r.start < w.offset)
				zeros.push_back(ZeroRange{ r.base, r.start, w.offset });
			if (end < r.end)
				zeros.push_back(ZeroRange{ r.base, end, r.end });
		}
	}
	zeros_.swap(zeros);
}

bool MemoryForwarding::known_zero(Value address, uint64_t bytes) const
{
	return !zeros_.empty() && known_zero(facts_of(address), bytes);
}

bool MemoryForwarding::known_zero(const AddressFacts& f, uint64_t bytes) const
{
	if (f.base == ValueKind::None)
		return false;
	for (const ZeroRange& r : zeros_)
		if (r.base.base == f.base && r.base.index == f.index && r.start <= f.offset &&
			f.offset + static_cast<int64_t>(bytes) <= r.end)
			return true;
	return false;
}

// Small records can be constructed with byte fields and read through
// an integer ABI carrier. Fold a load only when live store facts cover
// every requested byte of the private record.
Value MemoryForwarding::packed_literal(const Instruction& load, const AddressFacts& at)
{
	const uint64_t width = storage_bytes(load.type);
	if (width < 2 || width > 8 || !load.type.is_integer() || live_.empty() || live_.size() > 24)
		return Value::none();
	if (at.base != ValueKind::Slot || escaped_[at.index] || at.offset < 0 || at.offset > 16)
		return Value::none();
	const auto size = storage_bytes(body_.slots[at.index].type);
	if (size > 16 || static_cast<uint64_t>(at.offset) + width > size)
		return Value::none();
	unsigned covered = 0;
	uint64_t bits = 0;
	for (const auto id : live_)
	{
		const auto& part = facts_[id].known;
		if (part.generation != generation_ || part.at.base != at.base || part.at.index != at.index ||
			!part.value.is(ValueKind::Integer) || !part.type.is_integer() || part.bytes > 8 ||
			integer_bits(part.type.kind()) != 8 * part.bytes || part.at.offset < 0 || part.at.offset > 16)
			continue;
		const auto& literal = body_.literals[part.value.index];
		const auto first = std::max(at.offset, part.at.offset);
		const auto end = std::min(
			at.offset + static_cast<int64_t>(width), part.at.offset + static_cast<int64_t>(part.bytes));
		for (int64_t pos = first; pos < end; ++pos)
		{
			const auto dest = pos - at.offset;
			bits |= ((literal.low >> (8 * (pos - part.at.offset))) & 255) << (8 * dest);
			covered |= 1u << dest;
		}
	}
	return covered == (1u << width) - 1 ? integer_value(body_, normalize_integer(load.type, Literal{ bits, 0 }))
										: Value::none();
}

// An f32 or f64 load of bytes known as an integer literal of its width
// or as zero: the float literal of those bits (a constant built as
// eightbytes and read back as a double, the copy of static data split
// into words); None otherwise.
Value MemoryForwarding::float_bits(const Instruction& load, const AddressFacts& at)
{
	const bool wide = load.type.kind() == TypeKind::F64;
	if (known_zero(at, wide ? 8 : 4))
		return literal_value(body_, ValueKind::Float, load.type.kind(), Literal());
	const TypeKind twins[2] = { wide ? TypeKind::I64 : TypeKind::I32, wide ? TypeKind::I64 : TypeKind::U32 };
	for (TypeKind twin : twins)
	{
		const Known* other = find(key_of(at, load.ops[0], Type::scalar(twin)));
		if (other != nullptr && other->generation == generation_ && other->value.is(ValueKind::Integer))
		{
			Literal bits = body_.literals[other->value.index];
			bits.low &= wide ? ~0ull : 0xffffffffull;
			bits.high = 0;
			return literal_value(body_, ValueKind::Float, load.type.kind(), bits);
		}
	}
	return Value::none();
}

// The most zero ranges one point of the walk keeps (the oldest goes).
const size_t kMaxZeroRanges = 16;

void MemoryForwarding::note_zero(Value address, uint64_t bytes, uint32_t offset)
{
	AddressFacts f = facts_of(address);
	if (f.base == ValueKind::None || bytes == 0 || bytes >= (static_cast<uint64_t>(1) << 32))
		return;
	if (zeros_.size() >= kMaxZeroRanges)
		zeros_.erase(zeros_.begin());
	const int64_t start = f.offset + offset;
	f.offset = 0;
	zeros_.push_back(ZeroRange{ f, start, start + static_cast<int64_t>(bytes) });
}

// The most facts one point of the walk keeps (each write rechecks them).
const size_t kMaxFacts = 64;

void MemoryForwarding::remember(Value address, Type type, Value value, bool typed)
{
	const AddressFacts f = facts_of(address);
	remember_at(f, key_of(f, address, type), type, value, typed, true);
}

// The narrow scalar of a sign or zero extension occupies the first
// bytes of a little-endian store. A zero extension also fixes its suffix.
// Both are ordinary memory facts and die on an overlapping write.
void MemoryForwarding::remember_extension(const Instruction& store)
{
	if (!store.type.is_integer() || !store.ops[0].is(ValueKind::Temp))
		return;
	const InstId def = body_.temps[store.ops[0].index].def;
	if (def == kNoId)
		return;
	const Instruction& cv = body_.instructions[def];
	if (cv.op != Opcode::Convert ||
		(cv.sub != static_cast<uint8_t>(ConvertOp::ZExt) && cv.sub != static_cast<uint8_t>(ConvertOp::SExt)))
		return;
	const Type from = convert_source_type(cv);
	const uint64_t bytes = storage_bytes(from), wide = storage_bytes(store.type);
	if (!from.is_integer() || from.kind() == TypeKind::I1 || bytes >= wide || wide > 8 ||
		!cv.ops[0].is(ValueKind::Temp) || body_.temps[cv.ops[0].index].type != from)
		return;
	remember(store.ops[1], from, cv.ops[0], false);
	if (cv.sub == static_cast<uint8_t>(ConvertOp::ZExt))
		note_zero(store.ops[1], wide - bytes, bytes);
}

void MemoryForwarding::remember_at(
	const AddressFacts& f, const Key& key, Type type, Value value, bool typed, bool written)
{
	const uint32_t* at = index_.find(key);
	Known* found = at != nullptr ? &facts_[*at].known : nullptr;
	const bool live = found != nullptr && found->generation == generation_;
	if (!live && live_.size() >= kMaxFacts)
		invalidate_all();
	const Known fact = { value, generation_, typed, written, type, f, storage_bytes(type) };
	uint32_t entry;
	if (found != nullptr)
	{
		entry = *at;
		undo_.push_back(std::make_pair(entry, *found));
		*found = fact;
	}
	else
	{
		entry = static_cast<uint32_t>(facts_.size());
		undo_.push_back(std::make_pair(entry, Known{ Value::none(), 0, false, false, type, AddressFacts(), 0 }));
		facts_.push_back(Fact{ key, fact });
		index_.insert(key, entry);
	}
	if (!live)
		live_.push_back(entry);
}

// Slots whose address reaches anything but loads, stores (as the address),
// index/copy chains, copyobj and zeroinit. A slot's address stored into the
// slot itself leaves only when something reads it (drop_self_pointers). An
// argument for a parameter its callee does not keep (unkept_argument) stays
// too: that call reads and writes the slot (passed_), nothing else reaches it.
void MemoryForwarding::escapes()
{
	escaped_.assign(body_.slots.size(), 0);
	opened_.clear();
	// (An empty table: the unit has no sealed global.)
	const bool watched = c_.sealed != nullptr && !c_.sealed->empty();
	passed_.clear();
	any_passed_ = false;
	self_stores_.clear();
	address_.assign(body_.temps.size(), AddressFacts());
	allocation_.clear();
	allocation_left_.clear();
	auto stepped = [&](const Instruction& inst) {
		if (inst.ops[0].is(ValueKind::Temp) && inst.ops[0].index < allocation_.size())
			allocation_[inst.result] = allocation_[inst.ops[0].index];
	};
	for (BlockId b : body_.layout)
		for (InstId i = body_.blocks[b].first; i != kNoId; i = body_.instructions[i].next)
		{
			const Instruction& inst = body_.instructions[i];
			if (inst.op == Opcode::Addr && inst.result != kNoId)
			{
				address_[inst.result] = facts_of(inst.ops[0]);
				continue;
			}
			if (inst.op == Opcode::Copy && inst.type.is_pointer() && inst.result != kNoId)
			{
				stepped(inst);
				address_[inst.result] = facts_of(inst.ops[0]);
				continue;
			}
			if (inst.op == Opcode::Index && inst.result != kNoId)
			{
				stepped(inst);
				AddressFacts f = facts_of(inst.ops[0]);
				if (f.base != ValueKind::None && inst.ops[1].is(ValueKind::Integer))
				{
					f.offset += static_cast<int64_t>(body_.literals[inst.ops[1].index].low) *
						static_cast<int64_t>(storage_bytes(inst.type));
					address_[inst.result] = f;
					continue;
				}
				if (f.base == ValueKind::Slot)
					escaped_[f.index] = 1;
				open_global(f);
				continue;
			}
			// A phi may name an address defined later in layout: phis
			// are examined once every address is known.
			if (inst.op == Opcode::Phi)
				continue;
			uint32_t position = 0;
			// (Storage given back to `free` goes nowhere a pointer reads it.)
			const bool release = inst.op == Opcode::Call && !allocation_.empty() && releasing_call(c_.program, inst);
			for_each_operand(body_, inst, [&](const Value& v) {
				const uint32_t at = position++;
				const bool address_use = (inst.op == Opcode::Load && at == 0) ||
					(inst.op == Opcode::Store && at == 1) || inst.op == Opcode::CopyObject ||
					inst.op == Opcode::ZeroInit || (release && at == 3);
				if (address_use)
					return;
				if (watched)
					open_operand(v);
				// Only a known local address or tracked allocation can escape
				// here. Scalar temporaries and literal operands need no facts.
				if (!v.is(ValueKind::Slot) &&
					(!v.is(ValueKind::Temp) ||
						(address_[v.index].base != ValueKind::Slot &&
							(v.index >= allocation_.size() || allocation_[v.index] == kNoId))))
					return;
				const AddressFacts f = facts_of(v);
				if (inst.op == Opcode::Store && f.base == ValueKind::Slot)
				{
					const AddressFacts to = facts_of(inst.ops[1]);
					if (to.base == ValueKind::Slot && to.index == f.index)
					{
						self_stores_.emplace_back(b, i);
						return;
					}
				}
				if (f.base == ValueKind::Slot && at >= 3 && unkept_argument(c_.program, inst, at - 3))
				{
					passed_.resize(body_.slots.size(), 0);
					passed_[f.index] = 1;
					any_passed_ = true;
					return;
				}
				if (f.base == ValueKind::Slot && (v.is(ValueKind::Temp) || inst.op != Opcode::Load))
					escaped_[f.index] = 1;
				if (inst.op != Opcode::Compare && v.is(ValueKind::Temp) && v.index < allocation_.size() &&
					allocation_[v.index] != kNoId)
					allocation_left_[allocation_[v.index]] = 1;
			});
			if (inst.op == Opcode::Call && fresh_result_call(c_.program, inst))
			{
				if (allocation_.empty())
				{
					allocation_.assign(body_.temps.size(), kNoId);
					allocation_left_.assign(body_.temps.size(), 0);
				}
				allocation_[inst.result] = inst.result;
			}
		}
	for (BlockId b : body_.layout)
		for (InstId i = body_.blocks[b].first; i != kNoId && body_.instructions[i].op == Opcode::Phi;
			i = body_.instructions[i].next)
			for_each_operand(body_, body_.instructions[i], [&](const Value& v) {
				if (watched)
					open_operand(v);
				if (!v.is(ValueKind::Slot) &&
					(!v.is(ValueKind::Temp) ||
						(address_[v.index].base != ValueKind::Slot &&
							(v.index >= allocation_.size() || allocation_[v.index] == kNoId))))
					return;
				const AddressFacts f = facts_of(v);
				if (f.base == ValueKind::Slot)
					escaped_[f.index] = 1;
				if (v.is(ValueKind::Temp) && v.index < allocation_.size() && allocation_[v.index] != kNoId)
					allocation_left_[allocation_[v.index]] = 1;
			});
	drop_self_pointers();
}

// Whether `call` is given the address of private slot `slot` (passed_): it
// may read and write all of it.
bool MemoryForwarding::passes_slot(const Instruction& call, uint32_t slot) const
{
	if (!any_passed_ || call.op != Opcode::Call || slot >= passed_.size() || !passed_[slot] || escaped_[slot])
		return false;
	for (uint32_t k = 0; k < call.extra_count; ++k)
	{
		const AddressFacts f = facts_of(body_.operands[call.extra_first + k]);
		if (f.base == ValueKind::Slot && f.index == slot)
			return true;
	}
	return false;
}

// The facts of the private slots a call is given lapse (passes_slot).
void MemoryForwarding::forget_passed(const Instruction& call)
{
	if (!any_passed_ || call.op != Opcode::Call)
		return;
	for (uint32_t k = 0; k < call.extra_count; ++k)
	{
		const AddressFacts f = facts_of(body_.operands[call.extra_first + k]);
		if (f.base == ValueKind::Slot && f.index < passed_.size() && passed_[f.index] && !escaped_[f.index])
			invalidate(Value::slot(f.index), ~static_cast<uint64_t>(0) >> 1);
	}
}

// A slot that holds its own address (an object's pointer to its own array)
// keeps it private when no load, copy or call reads those bytes: the stores
// go. Otherwise the address leaves through them.
void MemoryForwarding::drop_self_pointers()
{
	// (Most slots that store their own address leave some other way. A call
	// given the slot (passed_) may load the address it holds and keep it.)
	auto slot_of = [&](InstId s) { return facts_of(body_.instructions[s].ops[1]).index; };
	for (const auto& s : self_stores_)
		if ((body_.instructions[s.second].flags & IF_VOLATILE) != 0 || (any_passed_ && passed_[slot_of(s.second)]))
			escaped_[slot_of(s.second)] = 1;
	size_t kept = 0;
	for (const auto& s : self_stores_)
		if (!escaped_[slot_of(s.second)])
			self_stores_[kept++] = s;
	self_stores_.resize(kept);
	if (self_stores_.empty())
		return;
	std::vector<uint8_t> holds(body_.slots.size(), 0);
	for (const auto& s : self_stores_)
		holds[slot_of(s.second)] = 1;
	auto overlaps = [&](const AddressFacts& f, uint64_t bytes) {
		for (const auto& s : self_stores_)
		{
			const Instruction& store = body_.instructions[s.second];
			const AddressFacts to = facts_of(store.ops[1]);
			if (to.index == f.index && to.offset < f.offset + static_cast<int64_t>(bytes) &&
				f.offset < to.offset + static_cast<int64_t>(storage_bytes(store.type)))
				return true;
		}
		return false;
	};
	for (BlockId b : body_.layout)
		for (InstId i = body_.blocks[b].first; i != kNoId; i = body_.instructions[i].next)
		{
			const Instruction& inst = body_.instructions[i];
			if (inst.op != Opcode::Load && inst.op != Opcode::CopyObject)
				continue;
			const AddressFacts f = facts_of(inst.ops[0]);
			if (f.base != ValueKind::Slot || !holds[f.index] || escaped_[f.index])
				continue;
			const uint64_t bytes = inst.op == Opcode::Load ? storage_bytes(inst.type)
														   : static_cast<uint64_t>(inst.immediate);
			if (overlaps(f, bytes))
				escaped_[f.index] = 1;
		}
	for (const auto& s : self_stores_)
	{
		if (escaped_[slot_of(s.second)])
			continue;
		InstId prev = kNoId;
		for (InstId i = body_.blocks[s.first].first; i != s.second; i = body_.instructions[i].next)
			prev = i;
		unlink_after(body_, s.first, prev, s.second);
		++c_.stats.stores_removed;
		changed_ = true;
	}
	self_stores_.clear();
}

bool MemoryForwarding::reuse_call(const Instruction& call)
{
	const Signature* boundary = c_.program.call_boundary(call);
	if (boundary == nullptr || !boundary->boundary.repeatable)
	{
		// Even a read-only call can observe or alter non-memory state.
		call_count_ = call_next_ = 0;
		return false;
	}
	if (call.result == kNoId || call.type.is_void() || call.type.is_object() || call.type.is_vector() ||
		call.extra_count > 4 || boundary->boundary.arity != ir_model::CAM_FIXED ||
		boundary->parameter_count != call.extra_count || boundary->boundary.returns == ir_model::CRM_NORETURN)
		return false;
	const Parameter* parameters = c_.program.parameters_of(*boundary);
	for (unsigned i = 0; i < call.extra_count; ++i)
		if (parameters[i].pass != ir_model::PPM_DIRECT || parameters[i].type.is_object())
			return false;
	RepeatedCall entry = {};
	entry.signature = static_cast<SignatureId>(boundary - c_.program.signatures.data());
	entry.type = call.type;
	entry.arguments = call.extra_count;
	entry.epoch = boundary->boundary.effects == ir_model::CFXM_READNONE ? 0 : call_epoch_;
	call_has_reads_ = call_has_reads_ || entry.epoch != 0;
	entry.operands[0] = call.ops[0];
	for (unsigned i = 0; i < call.extra_count; ++i)
		entry.operands[i + 1] = body_.operands[call.extra_first + i];
	entry.hash = type_key(call.type) ^ (static_cast<uint64_t>(entry.signature) << 32) ^ entry.epoch;
	for (unsigned i = 0; i <= entry.arguments; ++i)
	{
		const Value value = entry.operands[i];
		entry.hash = (entry.hash ^ value.index ^ (static_cast<uint64_t>(value.kind) << 32) ^
						 (static_cast<uint64_t>(value.float_kind) << 40)) *
			0x100000001b3ULL;
	}
	for (unsigned i = 0; i < call_count_; ++i)
	{
		const RepeatedCall& known = calls_[i];
		if (entry.hash != known.hash || entry.signature != known.signature || entry.epoch != known.epoch ||
			entry.type != known.type || entry.arguments != known.arguments)
			continue;
		bool equal = true;
		for (unsigned k = 0; k <= entry.arguments; ++k)
			equal = equal && entry.operands[k] == known.operands[k];
		if (equal)
		{
			repl_[call.result] = Value::temp(known.result);
			replaced_ = changed_ = true;
			++c_.stats.reused;
			return true;
		}
	}
	entry.result = call.result;
	if (call_count_ < 16)
		calls_[call_count_++] = entry;
	else
	{
		calls_[call_next_] = entry;
		call_next_ = (call_next_ + 1) % 16;
	}
	return false;
}

// A repeatable read-only call cannot observe a write to exclusive result
// storage until its address escapes. Other memory facts retain their usual
// invalidation rules. The escape graph is built only for an active cache.
void MemoryForwarding::note_call_write(Value destination, uint64_t bytes)
{
	if (call_count_ == 0 || !call_has_reads_)
		return;
	const AddressFacts at = facts_of(destination);
	if (result_bytes_ != 0 && at.base == ValueKind::Temp && at.index == 0 && at.offset >= 0 &&
		static_cast<uint64_t>(at.offset) <= result_bytes_ && bytes <= result_bytes_ - static_cast<uint64_t>(at.offset))
	{
		if (!result_escape_checked_)
		{
			result_escaped_ = exclusive_result_escapes(c_.program, body_);
			result_escape_checked_ = true;
		}
		if (!result_escaped_)
			return;
	}
	++call_epoch_;
}

// A previous narrower access may already have read the low bytes
// of a packed word. Both facts must still describe this memory at the
// cut. Reusing the narrow SSA value can also expose a repeated guard.
Value MemoryForwarding::previous_field(const Instruction& cut)
{
	if (cut.sub != static_cast<unsigned>(ConvertOp::Trunc) || !cut.ops[0].is(ValueKind::Temp) ||
		!cut.type.is_integer() || cut.type.kind() == TypeKind::I1)
		return Value::none();
	const auto def = body_.temps[cut.ops[0].index].def;
	if (def == kNoId || body_.instructions[def].op != Opcode::Load || (body_.instructions[def].flags & IF_VOLATILE))
		return Value::none();
	const auto& load = body_.instructions[def];
	Key key = key_of(load.ops[0], cut.type);
	const auto* narrow = find(key);
	if (narrow == nullptr || narrow->generation != generation_ || narrow->value.is(ValueKind::None))
		return Value::none();
	key.type = type_key(load.type);
	const auto* wide = find(key);
	return wide != nullptr && wide->generation == generation_ && wide->value == cut.ops[0] ? narrow->value
																						   : Value::none();
}

void MemoryForwarding::process(BlockId block)
{
	const bool arm = target_model::is_aarch64(c_.program.target);
	unsigned stores = 0;
	call_count_ = call_next_ = 0;
	call_epoch_ = 1;
	call_has_reads_ = false;
	InstId prev = kNoId;
	InstId zero_store = kNoId, zero_prev = kNoId; // the last store of zero, address arithmetic after it
	for (InstId i = body_.blocks[block].first; i != kNoId;)
	{
		Instruction& inst = body_.instructions[i];
		const InstId next = inst.next;
		if (replaced_)
			for_each_operand(body_, inst, [&](Value& v) {
				while (v.is(ValueKind::Temp) && v.index < repl_.size() && !repl_[v.index].is(ValueKind::None))
					v = repl_[v.index];
			});
		if (inst.op == Opcode::Convert && arm)
		{
			const auto field = previous_field(inst);
			if (!field.is(ValueKind::None))
			{
				repl_[inst.result] = field;
				unlink_after(body_, block, prev, i);
				changed_ = replaced_ = true;
				i = next;
				continue;
			}
		}
		if (inst.op == Opcode::Call)
		{
			if (reuse_call(inst))
			{
				unlink_after(body_, block, prev, i);
				i = next;
				continue;
			}
		}
		else if ((inst.flags & IF_VOLATILE) != 0)
			call_count_ = call_next_ = 0;
		else if (inst.op == Opcode::Store || inst.op == Opcode::CopyObject || inst.op == Opcode::ZeroInit)
			note_call_write(inst.op == Opcode::ZeroInit ? inst.ops[0] : inst.ops[1],
				inst.op == Opcode::Store ? storage_bytes(inst.type) : static_cast<uint64_t>(inst.immediate));
		else if (inst.op != Opcode::Load && !is_pure(inst))
			call_count_ = call_next_ = 0;
		if (inst.op == Opcode::Load && (inst.flags & IF_VOLATILE) == 0)
		{
			const auto at = facts_of(inst.ops[0]);
			const Key key = key_of(at, inst.ops[0], inst.type);
			const Known* found = find(key);
			const bool integral = inst.type.is_pointer() ||
				(inst.type.is_integer() && inst.type.kind() != TypeKind::I128);
			if (found != nullptr && found->generation == generation_ && !found->value.is(ValueKind::None))
				repl_[inst.result] = found->value;
			else if (integral && known_zero(at, storage_bytes(inst.type)))
				repl_[inst.result] = integer_value(body_, Literal());
			else if (inst.type.kind() == TypeKind::F32 || inst.type.kind() == TypeKind::F64)
				repl_[inst.result] = float_bits(inst, at);
			else if (integral)
			{
				// A same-width access of the other integer (or pointer)
				// type read or wrote the same bits: the load becomes a copy
				// retyping that value.
				const Known* other = find(key_of(at, inst.ops[0], same_width_twin(inst.type, body_.pointer_type())));
				if (other != nullptr && other->generation == generation_ && !other->value.is(ValueKind::None) &&
					!(other->value.is_literal() && (inst.type.is_pointer() || other->type.is_pointer())))
				{
					inst.op = Opcode::Copy;
					inst.ops[0] = other->value;
					remember_at(at, key, inst.type, Value::temp(inst.result), (inst.flags & IF_TYPED) != 0, false);
					++c_.stats.loads_reused;
					changed_ = true;
					prev = i;
					i = next;
					continue;
				}
				if (arm)
					repl_[inst.result] = packed_literal(inst, at);
			}
			if (!repl_[inst.result].is(ValueKind::None))
			{
				unlink_after(body_, block, prev, i);
				++c_.stats.loads_reused;
				changed_ = true;
				replaced_ = true;
				i = next;
				continue;
			}
			const InstId moved = live_.empty() ? kNoId : moved_load(block, prev, i, at);
			if (moved != kNoId)
			{
				i = moved; // the instructions up to the new stores, examined next
				continue;
			}
			remember_at(at, key, inst.type, Value::temp(inst.result), (inst.flags & IF_TYPED) != 0, false);
		}
		else if (inst.op == Opcode::Store)
		{
			if (!(inst.flags & IF_VOLATILE) && ++stores == 2)
				store_blocks_.push_back(block);
			const Value v = inst.ops[0];
			const uint64_t bytes = storage_bytes(inst.type);
			const bool zero = stores_zero(body_, inst);
			if ((inst.flags & IF_VOLATILE) == 0)
			{
				// An ordinary store of what the location already holds
				// changes nothing. Volatile accesses remain observable.
				const Known* found = find(key_of(inst.ops[1], inst.type));
				if ((zero && known_zero(inst.ops[1], bytes)) ||
					(found != nullptr && found->generation == generation_ && found->value == v))
				{
					unlink_after(body_, block, prev, i);
					++c_.stats.stores_removed;
					changed_ = true;
					i = next;
					continue;
				}
			}
			// A volatile store writes its location too (remembering nothing:
			// each volatile access stays).
			invalidate(inst.ops[1], bytes, &inst);
			const bool exact = v.is_literal() ? !inst.type.is_float() || v.is(ValueKind::Float)
											  : v.is(ValueKind::Temp) && body_.temps[v.index].type == inst.type;
			if (exact && !v.is(ValueKind::Slot) && (inst.flags & IF_VOLATILE) == 0)
			{
				remember(inst.ops[1], inst.type, v, (inst.flags & IF_TYPED) != 0);
				if (target_model::is_aarch64(c_.program.target))
					remember_extension(inst);
			}
			if (zero && (inst.flags & IF_VOLATILE) == 0)
				note_zero(inst.ops[1], bytes);
		}
		else if (inst.op == Opcode::Load || inst.op == Opcode::Exception || inst.op == Opcode::ExceptionSelector)
		{
			// A volatile load writes nothing; it is never reused.
		}
		else if (inst.op == Opcode::CopyObject)
		{
			InstId rewritten = known_copy(block, prev, i);
			if (rewritten == kNoId)
				rewritten = field_copy(block, prev, i);
			if (rewritten != kNoId)
			{
				i = rewritten; // a zeroinit and stores, or the stores alone, examined next
				continue;
			}
			invalidate(inst.ops[1], static_cast<uint64_t>(inst.immediate));
			copy_facts(inst);
		}
		else if (inst.op == Opcode::ZeroInit)
		{
			if (zero_store != kNoId && absorb_zero_store(block, zero_prev, zero_store, inst) && prev == zero_store)
				prev = zero_prev;
			invalidate(inst.ops[0], static_cast<uint64_t>(inst.immediate));
			note_zero(inst.ops[0], static_cast<uint64_t>(inst.immediate));
		}
		else if (inst.op == Opcode::Call && (allocation_call(c_.program, inst) || errno_only_call(c_.program, inst)))
			forget_errno();
		else if (may_write_memory(c_.program, inst) && !region_marker(inst.op))
		{
			const FunctionWrites* writes = bounded_call_writes(c_.program, inst);
			if (writes != nullptr)
				invalidate(body_.operands[inst.extra_first + writes->parameter], writes->bytes);
			else
			{
				invalidate(Value::none(), ~static_cast<uint64_t>(0) >> 1); // private slots survive
				forget_passed(inst);                                       // but those it is given
			}
		}
		if (inst.op == Opcode::Store && !(inst.flags & IF_VOLATILE) && stores_zero(body_, inst))
		{
			zero_store = i;
			zero_prev = prev;
		}
		else if (!is_pure(inst))
			zero_store = kNoId;
		prev = i;
		i = next;
	}
}

// A store of zero to the bytes just before a zeroing, with only address
// arithmetic between them, joins the zeroing (a member array's `{0}` lowers
// as its first element's store and a zeroing of the rest): one zeroing
// writes them all, and a wide read of the whole forwards from one store.
bool MemoryForwarding::absorb_zero_store(BlockId block, InstId prev, InstId id, Instruction& zero)
{
	const Instruction& store = body_.instructions[id];
	const uint64_t width = storage_bytes(store.type);
	const AddressFacts a = facts_of(store.ops[1]), b = facts_of(zero.ops[0]);
	if ((zero.flags & IF_VOLATILE) != 0 || a.base == ValueKind::None || a.base != b.base || a.index != b.index ||
		a.offset + static_cast<int64_t>(width) != b.offset)
		return false;
	// The start's alignment: the zeroing's less the store's width, or the
	// slot's at that offset.
	unsigned align = std::min<unsigned>(zero.sub, static_cast<unsigned>(__builtin_ctzll(width)));
	if (a.base == ValueKind::Slot && a.offset >= 0)
		align = std::max(align,
			std::min<unsigned>(body_.slots[a.index].type.align_log2,
				a.offset == 0 ? 63u : static_cast<unsigned>(__builtin_ctzll(static_cast<uint64_t>(a.offset)))));
	zero.ops[0] = store.ops[1];
	zero.immediate += static_cast<int64_t>(width);
	zero.sub = static_cast<uint8_t>(align);
	unlink_after(body_, block, prev, id);
	++c_.stats.stores_removed;
	changed_ = true;
	return true;
}

// What a copy's source is known to hold within the copied bytes holds at
// the same place of its destination after it (another object): each live
// fact, and each zero range. A loop over a copied aggregate, the tail of
// a tuple built by copies, then reads the values the copy left in place.
void MemoryForwarding::copy_facts(const Instruction& copy)
{
	const int64_t bytes = copy.immediate;
	const AddressFacts src = facts_of(copy.ops[0]), dst = facts_of(copy.ops[1]);
	if ((copy.flags & IF_VOLATILE) != 0 || bytes <= 0 || src.base == ValueKind::None || dst.base == ValueKind::None ||
		(src.base == dst.base && src.index == dst.index))
		return;
	const size_t count = live_.size();
	for (size_t k = 0; k < count && live_.size() + 1 < kMaxFacts; ++k)
	{
		const Known f = facts_[live_[k]].known;
		const int64_t delta = f.at.offset - src.offset;
		if (f.generation != generation_ || f.value.is(ValueKind::None) || f.at.base != src.base ||
			f.at.index != src.index || delta < 0 || delta + static_cast<int64_t>(f.bytes) > bytes)
			continue;
		AddressFacts at = dst;
		at.offset += delta;
		remember_at(at, key_of(at, Value::none(), f.type), f.type, f.value, f.typed, f.written);
	}
	const size_t ranges = zeros_.size();
	for (size_t k = 0; k < ranges; ++k)
	{
		const ZeroRange r = zeros_[k];
		const int64_t start = std::max(r.start, src.offset), end = std::min(r.end, src.offset + bytes);
		if (r.base.base != src.base || r.base.index != src.index || start >= end)
			continue;
		if (zeros_.size() >= kMaxZeroRanges)
			break;
		AddressFacts base = dst;
		base.offset = 0;
		zeros_.push_back(ZeroRange{ base, dst.offset + (start - src.offset), dst.offset + (end - src.offset) });
	}
}

// A copy whose source bytes are all known -- zero ranges and integer
// literal facts of its base -- becomes a zeroinit of the destination and
// stores of its nonzero eightbytes (each narrowed to its nonzero bytes; at
// most kKnownCopyStores): a temporary built from constants and copied out
// (push_back(T())) is built in place, and its own writes die once nothing
// reads it (drop_unread_writes).
const uint64_t kKnownCopyBytes = 256;
const size_t kKnownCopyStores = 8;
const size_t kWholeCopyStores = 4;

InstId MemoryForwarding::known_copy(BlockId block, InstId prev, InstId id)
{
	const Instruction copy = body_.instructions[id];
	const uint64_t bytes = static_cast<uint64_t>(copy.immediate);
	const AddressFacts src = facts_of(copy.ops[0]);
	if ((copy.flags & IF_VOLATILE) != 0 || bytes == 0 || bytes > kKnownCopyBytes || src.base == ValueKind::None)
		return kNoId;
	std::vector<uint8_t> covered(bytes, 0), image(bytes, 0);
	for (const ZeroRange& r : zeros_)
		if (r.base.base == src.base && r.base.index == src.index)
			for (int64_t b = std::max(r.start, src.offset); b < r.end && b < src.offset + static_cast<int64_t>(bytes);
				++b)
				covered[static_cast<size_t>(b - src.offset)] = 1;
	for (uint32_t entry : live_)
	{
		const Known* found = &facts_[entry].known;
		if (found->generation != generation_ || !found->value.is(ValueKind::Integer) ||
			!(found->type.is_pointer() || (found->type.is_integer() && found->type.kind() != TypeKind::I128)))
			continue;
		const AddressFacts at = found->at;
		const int64_t offset = at.offset - src.offset, size = static_cast<int64_t>(found->bytes);
		if (at.base != src.base || at.index != src.index || offset < 0 || offset + size > static_cast<int64_t>(bytes))
			continue;
		const uint64_t low = body_.literals[found->value.index].low;
		for (int64_t b = 0; b < size; ++b)
		{
			covered[static_cast<size_t>(offset + b)] = 1;
			image[static_cast<size_t>(offset + b)] = static_cast<uint8_t>(low >> (8 * b));
		}
	}
	if (std::find(covered.begin(), covered.end(), 0) != covered.end())
		return kNoId;
	// Per eightbyte: the narrowest aligned store holding its nonzero bytes
	// after a zeroinit; or, for a small object, every eightbyte stored
	// whole (no zeroinit) when that takes fewer instructions.
	std::vector<std::pair<uint64_t, uint64_t>> narrow, whole; // (offset, width)
	for (uint64_t c = 0; c < bytes; c += 8)
	{
		uint64_t lo = 8, hi = 0;
		for (uint64_t b = 0; b < 8 && c + b < bytes; ++b)
			if (image[c + b] != 0)
			{
				lo = std::min(lo, b);
				hi = b + 1;
			}
		for (uint64_t at = c, width = 8; at < c + 8 && at < bytes; width /= 2)
			if (at + width <= bytes)
			{
				whole.push_back(std::make_pair(at, width));
				at += width;
			}
		if (hi == 0)
			continue;
		uint64_t width = 1;
		while (lo / width != (hi - 1) / width)
			width *= 2;
		const uint64_t at = c + lo / width * width;
		if (at + width > bytes)
			return kNoId;
		narrow.push_back(std::make_pair(at, width));
	}
	const bool zeroing = !(whole.size() <= kWholeCopyStores && whole.size() < narrow.size() + (bytes + 15) / 16 + 1);
	if (zeroing && narrow.size() > kKnownCopyStores)
		return kNoId;
	const std::vector<std::pair<uint64_t, uint64_t>>& parts = zeroing ? narrow : whole;
	const Value dst = copy.ops[1];
	const AddressFacts dst_facts = facts_of(dst);
	Instruction& zero = body_.instructions[id];
	zero.op = Opcode::ZeroInit;
	zero.type = Type::scalar(TypeKind::Void);
	zero.ops[0] = dst;
	zero.ops[1] = Value::none();
	InstId after = id;
	for (const std::pair<uint64_t, uint64_t>& part : parts)
	{
		Value address = dst;
		if (part.first != 0)
		{
			Instruction index = make_instruction(Opcode::Index, Type::scalar(TypeKind::I8));
			index.sub = ir_model::IPK_FIELD;
			index.ops[0] = dst;
			index.ops[1] = integer_value(body_, integer_literal(static_cast<int64_t>(part.first)));
			index.location = copy.location;
			const InstId at = append_instruction(body_, index);
			const TempId t = append_temp(body_, body_.pointer_type(), at);
			body_.instructions[at].result = t;
			insert_after(body_, block, after, at);
			after = at;
			address_.resize(body_.temps.size(), AddressFacts());
			repl_.resize(body_.temps.size(), Value::none());
			if (dst_facts.base != ValueKind::None)
			{
				address_[t] = dst_facts;
				address_[t].offset += static_cast<int64_t>(part.first);
			}
			address = Value::temp(t);
		}
		uint64_t value = 0;
		for (uint64_t b = 0; b < part.second; ++b)
			value |= static_cast<uint64_t>(image[part.first + b]) << (8 * b);
		const TypeKind kind = part.second == 1 ? TypeKind::U8
			: part.second == 2                 ? TypeKind::U16
			: part.second == 4                 ? TypeKind::U32
											   : TypeKind::I64;
		Instruction store = make_instruction(Opcode::Store, Type::scalar(kind));
		store.ops[0] = integer_value(body_, integer_literal(static_cast<int64_t>(value)));
		store.ops[1] = address;
		store.location = copy.location;
		const InstId at = append_instruction(body_, store);
		insert_after(body_, block, after, at);
		after = at;
	}
	++c_.stats.loads_reused;
	changed_ = true;
	if (zeroing)
		return id;
	const InstId first = body_.instructions[id].next;
	unlink_after(body_, block, prev, id);
	return first;
}

// The live facts that tile bytes [at.offset, at.offset + bytes) of at's
// object exactly, each byte in one stored integer, pointer or vector value
// (floating too when `floats`), a temp of the fact's type or a literal, in
// order: their count, at most kWholeCopyStores; 0 when they do not tile.
size_t MemoryForwarding::tile_parts(const AddressFacts& at, uint64_t bytes, bool floats, MovedPart* parts) const
{
	size_t count = 0;
	for (uint32_t entry : live_)
	{
		const Known& found = facts_[entry].known;
		const bool real = floats && (found.type.kind() == TypeKind::F32 || found.type.kind() == TypeKind::F64);
		if (found.generation != generation_ ||
			!(found.value.is(ValueKind::Integer) || found.value.is(ValueKind::Temp) ||
				(real && found.value.is(ValueKind::Float))) ||
			!(real || found.type.is_pointer() || found.type.is_vector() ||
				(found.type.is_integer() && found.type.kind() != TypeKind::I128)) ||
			(found.value.is(ValueKind::Temp) && !(body_.temps[found.value.index].type == found.type)))
			continue;
		const int64_t offset = found.at.offset - at.offset;
		if (found.at.base != at.base || found.at.index != at.index || offset < 0 ||
			offset + static_cast<int64_t>(found.bytes) > static_cast<int64_t>(bytes))
			continue;
		if (count == kWholeCopyStores)
			return 0;
		size_t k = count++;
		for (; k > 0 && parts[k - 1].offset > static_cast<uint64_t>(offset); --k)
			parts[k] = parts[k - 1];
		parts[k] = MovedPart{ static_cast<uint64_t>(offset), found.type, found.value, found.written };
	}
	uint64_t next = 0;
	for (size_t k = 0; k < count; ++k)
	{
		if (parts[k].offset != next)
			return 0;
		next += storage_bytes(parts[k].type);
	}
	return next == bytes ? count : 0;
}

// Stores of `parts` at their offsets from `dst`, inserted after `after`;
// the last one inserted.
InstId MemoryForwarding::store_parts(
	BlockId block, InstId after, Value dst, const MovedPart* parts, size_t count, uint32_t location)
{
	const AddressFacts dst_facts = facts_of(dst);
	for (size_t k = 0; k < count; ++k)
	{
		const MovedPart& part = parts[k];
		Value address = dst;
		if (part.offset != 0)
		{
			Instruction index = make_instruction(Opcode::Index, Type::scalar(TypeKind::I8));
			index.sub = ir_model::IPK_FIELD;
			index.ops[0] = dst;
			index.ops[1] = integer_value(body_, integer_literal(static_cast<int64_t>(part.offset)));
			index.location = location;
			const InstId at = append_instruction(body_, index);
			const TempId t = append_temp(body_, body_.pointer_type(), at);
			body_.instructions[at].result = t;
			insert_after(body_, block, after, at);
			after = at;
			address_.resize(body_.temps.size(), AddressFacts());
			repl_.resize(body_.temps.size(), Value::none());
			if (dst_facts.base != ValueKind::None)
			{
				address_[t] = dst_facts;
				address_[t].offset += static_cast<int64_t>(part.offset);
			}
			address = Value::temp(t);
		}
		Instruction store = make_instruction(Opcode::Store, part.type);
		store.ops[0] = part.value;
		store.ops[1] = address;
		store.location = location;
		const InstId at = append_instruction(body_, store);
		insert_after(body_, block, after, at);
		after = at;
	}
	return after;
}

// A small copy whose source the facts tile exactly (tile_parts, no
// floating values) becomes stores of those values: a pair built from a
// variable and copied out (push_back(make_pair(b, 0u))) no longer reloads
// the temporary whole right after its narrower stores, which store
// forwarding cannot serve.
InstId MemoryForwarding::field_copy(BlockId block, InstId prev, InstId id)
{
	const Instruction copy = body_.instructions[id];
	const uint64_t bytes = static_cast<uint64_t>(copy.immediate);
	const AddressFacts src = facts_of(copy.ops[0]);
	if ((copy.flags & IF_VOLATILE) != 0 || bytes == 0 || bytes > 8 * kWholeCopyStores || src.base == ValueKind::None)
		return kNoId;
	MovedPart parts[kWholeCopyStores];
	const size_t count = tile_parts(src, bytes, false, parts);
	if (count == 0)
		return kNoId;
	store_parts(block, id, copy.ops[1], parts, count, copy.location);
	++c_.stats.loads_reused;
	changed_ = true;
	const InstId first = body_.instructions[id].next;
	unlink_after(body_, block, prev, id);
	return first;
}

// A load whose one use is a store of its value just after it (a memory
// move) and whose bytes the facts tile with narrower values, or with one
// value of another type (tile_parts, floating values too), at least one of
// them stored, becomes stores of those values where the store writes: a
// result built from its fields in a temporary and copied out as integers
// (a call through a member pointer, inlined once the caller's pointer was
// known) is written where it goes, not reloaded whole right after its
// narrower stores, which store forwarding cannot serve; the temporary's
// writes then die unread. (Bytes only loaded before forward from memory to
// the wide load, and the destination's later wide reads would rebuild it.)
const unsigned kMoveScan = 8; // instructions searched after the load for the store

InstId MemoryForwarding::moved_load(BlockId block, InstId prev, InstId id, const AddressFacts& at)
{
	const Instruction load = body_.instructions[id];
	const Type type = load.type;
	const bool scalar = type.is_pointer() || type.kind() == TypeKind::F32 || type.kind() == TypeKind::F64 ||
		(type.is_integer() && type.kind() != TypeKind::I128 && type.kind() != TypeKind::I1);
	if (at.base == ValueKind::None || (load.flags & IF_TYPED) != 0 || !(scalar || type.is_vector()))
		return kNoId;
	MovedPart parts[kWholeCopyStores];
	const size_t count = tile_parts(at, storage_bytes(type), true, parts);
	if (count == 0 || (count == 1 && parts[0].type == type))
		return kNoId;
	bool written = false;
	for (size_t k = 0; k < count; ++k)
		written = written || parts[k].written;
	if (!written)
		return kNoId;
	const Value value = Value::temp(load.result);
	auto reads = [&](const Instruction& inst) {
		bool found = false;
		for_each_operand(body_, inst, [&](const Value& v) { found = found || v == value; });
		return found;
	};
	InstId before = id, use = load.next;
	for (unsigned n = 0; use != kNoId && !reads(body_.instructions[use]); ++n)
	{
		if (n == kMoveScan)
			return kNoId;
		before = use;
		use = body_.instructions[use].next;
	}
	if (use == kNoId)
		return kNoId;
	const Instruction store = body_.instructions[use];
	if (store.op != Opcode::Store || (store.flags & IF_VOLATILE) != 0 || !(store.ops[0] == value) ||
		store.ops[1] == value || !(store.type == type))
		return kNoId;
	if (!uses_counted_)
	{
		count_uses(body_, uses_);
		uses_counted_ = true;
	}
	if (load.result >= uses_.size() || uses_[load.result] != 1)
		return kNoId;
	Value dst = store.ops[1];
	while (dst.is(ValueKind::Temp) && dst.index < repl_.size() && !repl_[dst.index].is(ValueKind::None))
		dst = repl_[dst.index];
	const InstId last = store_parts(block, use, dst, parts, count, store.location);
	// (The counts the rewrite moves: the store's and the load's operands
	// go, the new instructions' come.)
	uses_.resize(body_.temps.size(), 0);
	auto count_operands = [&](const Instruction& inst, int step) {
		for_each_operand(body_, inst, [&](const Value& v) {
			if (v.is(ValueKind::Temp) && v.index < uses_.size())
				uses_[v.index] = static_cast<uint32_t>(static_cast<int>(uses_[v.index]) + step);
		});
	};
	for (InstId k = body_.instructions[use].next; k != body_.instructions[last].next; k = body_.instructions[k].next)
		count_operands(body_.instructions[k], 1);
	count_operands(store, -1);
	count_operands(load, -1);
	unlink_after(body_, block, before, use);
	unlink_after(body_, block, prev, id);
	++c_.stats.loads_reused;
	changed_ = true;
	return prev == kNoId ? body_.blocks[block].first : body_.instructions[prev].next;
}

// Writes to a private slot nothing reads (no load or copy from it, and no
// call is given it; its address reaches nothing else) go.
void MemoryForwarding::drop_unread_writes()
{
	address_.resize(body_.temps.size(), AddressFacts());
	if (std::find(escaped_.begin(), escaped_.end(), 0) == escaped_.end())
		return; // no private slot
	// (A slot passed to a call is read there.)
	std::vector<uint8_t> read(body_.slots.size(), 0);
	for (size_t s = 0; any_passed_ && s < passed_.size() && s < read.size(); ++s)
		read[s] = passed_[s];
	// (Once every private slot is read, no write goes.)
	size_t unread = 0;
	for (size_t s = 0; s < body_.slots.size(); ++s)
		unread += escaped_[s] == 0 && read[s] == 0 ? 1 : 0;
	for (size_t at = 0; at < body_.layout.size() && unread != 0; ++at)
		for (InstId i = body_.blocks[body_.layout[at]].first; i != kNoId && unread != 0; i = body_.instructions[i].next)
		{
			const Instruction& inst = body_.instructions[i];
			if (inst.op == Opcode::Load || inst.op == Opcode::CopyObject)
			{
				const AddressFacts f = facts_of(inst.ops[0]);
				if (f.base == ValueKind::Slot && !read[f.index])
				{
					read[f.index] = 1;
					unread -= escaped_[f.index] == 0 ? 1 : 0;
				}
			}
		}
	if (unread == 0)
		return;
	for (BlockId b : body_.layout)
	{
		InstId prev = kNoId;
		for (InstId i = body_.blocks[b].first; i != kNoId;)
		{
			const Instruction& inst = body_.instructions[i];
			const InstId next = inst.next;
			const Value target = inst.op == Opcode::Store ? inst.ops[1]
				: inst.op == Opcode::CopyObject           ? inst.ops[1]
				: inst.op == Opcode::ZeroInit             ? inst.ops[0]
														  : Value::none();
			const AddressFacts f = target.is(ValueKind::None) ? AddressFacts() : facts_of(target);
			if (f.base == ValueKind::Slot && !escaped_[f.index] && !read[f.index] && (inst.flags & IF_VOLATILE) == 0)
			{
				unlink_after(body_, b, prev, i);
				++c_.stats.stores_removed;
				changed_ = true;
			}
			else
				prev = i;
			i = next;
		}
	}
}

// An ordinary store dies when a later store in the block overwrites
// its bytes before anything may read them. Equal address values and types
// prove this without a fixed object offset; byte ranges from the same known
// root also allow a covering write. Only blocks already seen to contain two
// stores are walked.
const size_t kPendingStores = 32;

void MemoryForwarding::drop_overwritten_stores()
{
	if (store_blocks_.empty())
		return;
	struct Pending
	{
		InstId store;
		AddressFacts at;
		Value address;
		Type type;
		uint64_t bytes;
	};
	std::vector<Pending> pending;
	std::vector<uint8_t> dead;
	auto forget_read = [&](const AddressFacts& read, uint64_t bytes) {
		pending.erase(std::remove_if(pending.begin(), pending.end(),
						  [&](const Pending& p) { return may_alias(read, bytes, p.at, p.bytes); }),
			pending.end());
	};
	for (BlockId b : store_blocks_)
	{
		pending.clear();
		bool found = false;
		for (InstId i = body_.blocks[b].first; i != kNoId; i = body_.instructions[i].next)
		{
			const Instruction& inst = body_.instructions[i];
			if (inst.op == Opcode::Store && (inst.flags & IF_VOLATILE) == 0)
			{
				const AddressFacts at = facts_of(inst.ops[1]);
				const uint64_t bytes = storage_bytes(inst.type);
				// (An f80 store writes 10 of its 16 bytes.)
				const bool known = at.base != ValueKind::None;
				if (inst.type.is_object() || inst.type.kind() == TypeKind::F80 || (!known && bytes > 8))
				{
					pending.clear();
					continue;
				}
				for (size_t k = 0; k < pending.size();)
				{
					const Pending& p = pending[k];
					const Value address = inst.ops[1];
					const bool equal = p.address == address ||
						(p.address.is(ValueKind::Integer) && address.is(ValueKind::Integer) &&
							body_.literals[p.address.index].low == body_.literals[address.index].low);
					const bool same = equal && p.type == inst.type;
					const uint64_t offset = static_cast<uint64_t>(p.at.offset) - static_cast<uint64_t>(at.offset);
					const bool covered = known && p.at.base == at.base && p.at.index == at.index && offset <= bytes &&
						p.bytes <= bytes - offset;
					if (!same && !covered)
					{
						++k;
						continue;
					}
					dead.resize(body_.instructions.size(), 0);
					dead[p.store] = 1;
					found = true;
					pending.erase(pending.begin() + static_cast<std::ptrdiff_t>(k));
				}
				if (pending.size() < kPendingStores)
					pending.push_back(Pending{ i, at, inst.ops[1], inst.type, bytes });
			}
			else if (pending.empty() || is_pure(inst))
				continue;
			else if (inst.op == Opcode::Load && (inst.flags & IF_VOLATILE) == 0)
				forget_read(facts_of(inst.ops[0]), storage_bytes(inst.type));
			else
				pending.clear();
		}
		if (!found)
			continue;
		InstId prev = kNoId;
		for (InstId i = body_.blocks[b].first; i != kNoId;)
		{
			const InstId next = body_.instructions[i].next;
			if (i < dead.size() && dead[i] != 0)
			{
				unlink_after(body_, b, prev, i);
				++c_.stats.stores_removed;
				changed_ = true;
			}
			else
				prev = i;
			i = next;
		}
	}
}

// Whether `inst` may read slot `slot` (`bytes` long): a call; a load or
// copy from it, or from an address that may name it reading at most its
// bytes (an access is within one object: a wider one is not of the slot);
// any other use of its address.
bool MemoryForwarding::may_read_slot(const Instruction& inst, uint32_t slot, uint64_t bytes) const
{
	if (inst.op == Opcode::Asm || inst.op == Opcode::Call || is_eh_instruction(inst.op) || inst.op == Opcode::Throw ||
		inst.op == Opcode::Resume)
		return true;
	// Forming an address reads nothing (its uses are what count).
	if (inst.op == Opcode::Addr || inst.op == Opcode::Index || (inst.op == Opcode::Copy && inst.type.is_pointer()))
		return false;
	AddressFacts own;
	own.base = ValueKind::Slot;
	own.index = slot;
	auto reads = [&](Value address, uint64_t size) {
		const AddressFacts f = facts_of(address);
		if (f.base == ValueKind::Slot && f.index == slot)
			return true;
		return f.base != ValueKind::Slot && f.base != ValueKind::Symbol && size <= bytes &&
			may_alias(f, size, own, bytes);
	};
	if (inst.op == Opcode::Load)
		return (inst.flags & IF_VOLATILE) != 0 || reads(inst.ops[0], storage_bytes(inst.type));
	if (inst.op == Opcode::CopyObject && reads(inst.ops[0], static_cast<uint64_t>(inst.immediate)))
		return true;
	bool named = false;
	uint32_t position = 0;
	for_each_operand(body_, inst, [&](const Value& v) {
		const uint32_t at = position++;
		const bool address_use = (inst.op == Opcode::Load && at == 0) || (inst.op == Opcode::Store && at == 1) ||
			(inst.op == Opcode::CopyObject && at <= 1) || (inst.op == Opcode::ZeroInit && at == 0);
		if (!address_use)
		{
			const AddressFacts f = facts_of(v);
			named = named || (f.base == ValueKind::Slot && f.index == slot);
		}
	});
	return named;
}

// Whether `inst` may write any of slot `slot` (`bytes` long): a store,
// copy or zeroing whose target may be in it.
bool MemoryForwarding::may_write_slot(const Instruction& inst, uint32_t slot, uint64_t bytes) const
{
	if (inst.op == Opcode::Asm)
		return true;
	Value target = Value::none();
	uint64_t size = 0;
	if (inst.op == Opcode::Store)
	{
		target = inst.ops[1];
		size = storage_bytes(inst.type);
	}
	else if (inst.op == Opcode::ZeroInit || inst.op == Opcode::CopyObject)
	{
		target = inst.op == Opcode::ZeroInit ? inst.ops[0] : inst.ops[1];
		size = static_cast<uint64_t>(inst.immediate);
	}
	else
		return false;
	AddressFacts own;
	own.base = ValueKind::Slot;
	own.index = slot;
	return may_alias(facts_of(target), size, own, bytes);
}

// Whether `inst` writes all of slot `slot` (`bytes` long).
bool MemoryForwarding::overwrites_slot(const Instruction& inst, uint32_t slot, uint64_t bytes) const
{
	Value target = Value::none();
	uint64_t size = 0;
	if (inst.op == Opcode::Store)
	{
		target = inst.ops[1];
		size = storage_bytes(inst.type);
	}
	else if (inst.op == Opcode::ZeroInit || inst.op == Opcode::CopyObject)
	{
		target = inst.op == Opcode::ZeroInit ? inst.ops[0] : inst.ops[1];
		size = static_cast<uint64_t>(inst.immediate);
	}
	const AddressFacts f = target.is(ValueKind::None) ? AddressFacts() : facts_of(target);
	return f.base == ValueKind::Slot && f.index == slot && f.offset == 0 && size >= bytes;
}

// Whether slot `slot` holds nothing any path from the start of `start`
// reads: each overwrites it whole, or leaves the function, before an
// instruction may read it (at most kSinkBlocks blocks are walked).
const size_t kSinkBlocks = 64;

bool MemoryForwarding::slot_dead_from(BlockId start, uint32_t slot, uint64_t bytes) const
{
	std::vector<BlockId> work(1, start), seen(1, start);
	while (!work.empty())
	{
		const BlockId b = work.back();
		work.pop_back();
		if ((cfg_.flags[b] & BF_HANDLER) != 0)
			return false;
		bool overwritten = false;
		for (InstId i = body_.blocks[b].first; i != kNoId && !overwritten; i = body_.instructions[i].next)
		{
			const Instruction& inst = body_.instructions[i];
			if (may_read_slot(inst, slot, bytes))
				return false;
			overwritten = overwrites_slot(inst, slot, bytes);
		}
		if (overwritten)
			continue;
		for (uint32_t k = cfg_.succ_first[b]; k < cfg_.succ_first[b + 1]; ++k)
		{
			const BlockId s = cfg_.succs[k];
			if (std::find(seen.begin(), seen.end(), s) != seen.end())
				continue;
			if (seen.size() >= kSinkBlocks)
				return false;
			seen.push_back(s);
			work.push_back(s);
		}
	}
	return true;
}

// O2+: a store to a slot that nothing after it in its block may read,
// where the block branches two ways and the slot is dead along one of
// them (slot_dead_from), moves to the start of the other successor when
// that successor has no other predecessor. An inlined push_back's
// by-reference argument temporary is then stored only on the path that
// passes it to the growth call, not on every fast-path element.
void MemoryForwarding::sink_slot_stores()
{
	if (c_.level < 2)
		return;
	for (BlockId b : body_.layout)
	{
		const Instruction& term = body_.instructions[body_.blocks[b].last];
		if (term.op != Opcode::Branch || cfg_.succ_first[b + 1] - cfg_.succ_first[b] != 2 ||
			cfg_.succs[cfg_.succ_first[b]] == cfg_.succs[cfg_.succ_first[b] + 1])
			continue;
		// The last store to a slot in the block with nothing after it that
		// may read or write the slot (a later write through its address, a
		// copy into it, stays after it).
		InstId prev = kNoId, store = kNoId, store_prev = kNoId;
		uint32_t slot = 0;
		for (InstId i = body_.blocks[b].first; i != kNoId; prev = i, i = body_.instructions[i].next)
		{
			const Instruction& inst = body_.instructions[i];
			if (store != kNoId &&
				(may_read_slot(inst, slot, storage_bytes(body_.slots[slot].type)) ||
					may_write_slot(inst, slot, storage_bytes(body_.slots[slot].type))))
				store = kNoId;
			if (inst.op == Opcode::Store && (inst.flags & IF_VOLATILE) == 0 && inst.ops[1].is(ValueKind::Slot))
			{
				store = i;
				store_prev = prev;
				slot = inst.ops[1].index;
			}
		}
		if (store == kNoId)
			continue;
		const uint64_t bytes = storage_bytes(body_.slots[slot].type);
		if (!overwrites_slot(body_.instructions[store], slot, bytes))
			continue;
		const BlockId s0 = cfg_.succs[cfg_.succ_first[b]], s1 = cfg_.succs[cfg_.succ_first[b] + 1];
		BlockId live = kNoId;
		if (slot_dead_from(s1, slot, bytes))
			live = s0;
		else if (slot_dead_from(s0, slot, bytes))
			live = s1;
		if (live == kNoId || cfg_.pred_count(live) != 1 || (cfg_.flags[live] & BF_HANDLER) != 0)
			continue;
		InstId after = kNoId;
		for (InstId i = body_.blocks[live].first; i != kNoId && body_.instructions[i].op == Opcode::Phi;
			i = body_.instructions[i].next)
			after = i;
		unlink_after(body_, b, store_prev, store);
		insert_after(body_, live, after, store);
		++c_.stats.stores_removed;
		changed_ = true;
	}
}

// Whether the facts at the end of `block`'s immediate dominator, less what
// the paths from it write, hold at its start: the blocks those paths pass
// (walking back from the predecessors to the dominator: the arms of a
// diamond or of a chain of tests, a slow path's chain) number at most
// kArmBlocks and none is a handler; each one's writes lapse the facts they
// may alias (replay_arms).
const size_t kArmBlocks = 32;

bool MemoryForwarding::diamond_join(BlockId block)
{
	const BlockId dom = cfg_.idom[block];
	if (cfg_.pred_count(block) == 0)
		return false;
	if (arm_mark_.size() != body_.blocks.size())
		arm_mark_.assign(body_.blocks.size(), 0);
	++arm_epoch_;
	arms_.clear();
	BlockId from = block;
	for (size_t walked = 0;; from = arms_[walked++])
	{
		if (cfg_.pred_count(from) == 0)
			return false;
		for (uint32_t k = cfg_.pred_first[from]; k < cfg_.pred_first[from + 1]; ++k)
		{
			const BlockId p = cfg_.preds[k];
			if (p == dom || arm_mark_[p] == arm_epoch_)
				continue;
			if (arms_.size() == kArmBlocks || (cfg_.flags[p] & BF_HANDLER) != 0)
				return false;
			arm_mark_[p] = arm_epoch_;
			arms_.push_back(p);
		}
		if (walked == arms_.size())
			return true;
	}
}

void MemoryForwarding::replay_arms()
{
	for (BlockId p : arms_)
		for (InstId i = body_.blocks[p].first; i != kNoId; i = body_.instructions[i].next)
		{
			if (live_.empty() && zeros_.empty())
				return; // nothing left to lapse
			const Instruction& inst = body_.instructions[i];
			if (inst.op == Opcode::Store)
				invalidate(inst.ops[1], storage_bytes(inst.type), &inst);
			else if (inst.op == Opcode::CopyObject)
				invalidate(inst.ops[1], static_cast<uint64_t>(inst.immediate));
			else if (inst.op == Opcode::ZeroInit)
				invalidate(inst.ops[0], static_cast<uint64_t>(inst.immediate));
			else if (inst.op != Opcode::Load && inst.op != Opcode::Exception && inst.op != Opcode::ExceptionSelector &&
				!region_marker(inst.op) && may_write_memory(c_.program, inst))
			{
				invalidate(Value::none(), ~static_cast<uint64_t>(0) >> 1);
				forget_passed(inst);
			}
		}
}

bool MemoryForwarding::run()
{
	store_blocks_.clear();
	uses_counted_ = false;
	c_.ensure_cfg();
	if (cfg_.rpo.empty())
		return false;
	index_.clear(body_.instructions.size());
	facts_.clear();
	undo_.clear();
	live_.clear();
	zeros_.clear();
	saved_live_.clear();
	saved_zeros_.clear();
	escapes();
	repl_.assign(body_.temps.size(), Value::none());
	const DomChildren& tree = c_.ensure_dom();
	// (block, next child, undo mark, generation, saved live_ and zeros_)
	// per frame.
	struct Frame
	{
		BlockId block;
		uint32_t child;
		size_t undo;
		uint32_t generation;
		size_t live, zeros;
	};
	std::vector<Frame> stack;
	auto enter = [&](BlockId b) {
		stack.push_back(Frame{ b, 0, undo_.size(), generation_, saved_live_.size(), saved_zeros_.size() });
		saved_live_.insert(saved_live_.end(), live_.begin(), live_.end());
		saved_zeros_.insert(saved_zeros_.end(), zeros_.begin(), zeros_.end());
		// (Nothing known: a fresh generation is the same as inheriting.)
		const bool inherits = (!live_.empty() || !zeros_.empty()) && cfg_.idom[b] != kNoId &&
			(cfg_.flags[b] & BF_HANDLER) == 0 && diamond_join(b);
		if (!inherits)
		{
			generation_ = ++clock_;
			live_.clear();
			zeros_.clear();
		}
		else
			replay_arms();
		process(b);
	};
	enter(cfg_.rpo[0]);
	while (!stack.empty())
	{
		Frame& top = stack.back();
		if (tree.first[top.block] + top.child < tree.first[top.block + 1])
		{
			const BlockId child = tree.children[tree.first[top.block] + top.child++];
			enter(child);
			continue;
		}
		for (size_t u = undo_.size(); u > top.undo; --u)
		{
			const std::pair<uint32_t, Known>& e = undo_[u - 1];
			facts_[e.first].known = e.second; // generation 0: none
		}
		undo_.resize(top.undo);
		generation_ = top.generation;
		live_.assign(saved_live_.begin() + static_cast<std::ptrdiff_t>(top.live), saved_live_.end());
		zeros_.assign(saved_zeros_.begin() + static_cast<std::ptrdiff_t>(top.zeros), saved_zeros_.end());
		saved_live_.resize(top.live);
		saved_zeros_.resize(top.zeros);
		stack.pop_back();
	}
	// Uses in blocks the walk resolved later (phis on back edges).
	if (replaced_)
		for (BlockId b : body_.layout)
			for (InstId i = body_.blocks[b].first; i != kNoId; i = body_.instructions[i].next)
				for_each_operand(body_, body_.instructions[i], [&](Value& v) {
					while (v.is(ValueKind::Temp) && v.index < repl_.size() && !repl_[v.index].is(ValueKind::None))
						v = repl_[v.index];
				});
	drop_unread_writes();
	drop_overwritten_stores();
	if (body_.code_labels.empty())
		sink_slot_stores();
	phi_loads();
	return changed_;
}

// The value at `address` (type `type`) when control leaves `block`: the
// last load or store of that location before the end, searching back
// through single predecessors (at most kPhiLoadDepth blocks) and stopping
// at any write that may alias it.
const unsigned kPhiLoadDepth = 12;

// At most this many instructions are examined per question.
const unsigned kPhiLoadScan = 128;

// Whether `inst`, which may write memory (may_write_memory: the callers'
// cheap test first), may write the location `want` (key `key`, `type`,
// typed access `typed`): a store of another location that may alias it,
// an object copy or fill over it, or any other writer (a call) unless the
// location is a slot whose address never leaves the analysis and the call
// is not given it (passes_slot).
bool MemoryForwarding::may_clobber(
	const Instruction& inst, const Key& key, const AddressFacts& want, Type type, bool typed) const
{
	if (inst.op == Opcode::Store)
	{
		if ((inst.flags & IF_VOLATILE) != 0 || key_of(inst.ops[1], inst.type) == key)
			return true;
		const AddressFacts f = facts_of(inst.ops[1]);
		const bool apart = typed_apart((inst.flags & IF_TYPED) != 0, inst.type, typed, type) &&
			!(f.base != ValueKind::None && f.base == want.base && f.index == want.index);
		return !apart && may_alias(f, storage_bytes(inst.type), want, storage_bytes(type));
	}
	if (inst.op == Opcode::CopyObject || inst.op == Opcode::ZeroInit)
	{
		const Value dst = inst.op == Opcode::CopyObject ? inst.ops[1] : inst.ops[0];
		return may_alias(facts_of(dst), static_cast<uint64_t>(inst.immediate), want, storage_bytes(type));
	}
	if (want.base == ValueKind::Slot && passes_slot(inst, want.index))
		return true;
	return !((want.base == ValueKind::Slot && !escaped_[want.index]) || private_allocation(want));
}

Value MemoryForwarding::value_at_end(BlockId block, Value address, Type type, bool typed)
{
	const auto at = facts_of(address);
	return value_at_end(block, key_of(at, address, type), at, type, typed);
}

Value MemoryForwarding::value_at_end(BlockId block, const Key& key, const AddressFacts& want, Type type, bool typed)
{
	unsigned budget = kPhiLoadScan;
	for (unsigned depth = 0; depth < kPhiLoadDepth && block != kNoId; ++depth)
	{
		const std::pair<uint32_t, uint32_t> list = block_list(block);
		for (size_t k = list.second; k-- > 0;)
		{
			if (budget-- == 0)
				return Value::none();
			const Instruction& inst = body_.instructions[list_arena_[list.first + k]];
			if (inst.op == Opcode::Load)
			{
				if ((inst.flags & IF_VOLATILE) == 0 && type_key(inst.type) == key.type &&
					key_of(inst.ops[0], inst.type) == key)
					return Value::temp(inst.result);
				continue;
			}
			if (!may_write_memory(c_.program, inst))
				continue;
			if (inst.op == Opcode::Store && (inst.flags & IF_VOLATILE) == 0 && type_key(inst.type) == key.type &&
				key_of(inst.ops[1], inst.type) == key)
			{
				const Value v = inst.ops[0];
				const bool exact = v.is_literal() ? !type.is_float() || v.is(ValueKind::Float)
												  : v.is(ValueKind::Temp) && body_.temps[v.index].type == type;
				return exact ? v : Value::none();
			}
			if (may_clobber(inst, key, want, type, typed))
				return Value::none();
		}
		// (An exception or a kept code address enters such a block from
		// code that no predecessor edge names.)
		if ((cfg_.flags[block] & (BF_HANDLER | BF_ADDRESS)) != 0)
			return Value::none();
		if (cfg_.pred_count(block) == 1)
		{
			block = cfg_.preds[cfg_.pred_first[block]];
			continue;
		}
		// A join: its immediate dominator's value when nothing on the paths
		// between writes the location (a fast path's store, merged with a
		// slow path that stored elsewhere).
		if (!diamond_join(block))
			return Value::none();
		for (BlockId p : arms_)
			for (InstId i = body_.blocks[p].first; i != kNoId; i = body_.instructions[i].next)
			{
				if (budget-- == 0)
					return Value::none();
				const Instruction& inst = body_.instructions[i];
				if (may_write_memory(c_.program, inst) && may_clobber(inst, key, want, type, typed))
					return Value::none();
			}
		block = cfg_.idom[block];
	}
	return Value::none();
}

// A load through a phi of addresses (or a copy of one) in the phi's block
// reads, on each incoming edge, the value that edge's address held: a phi
// of those values when every predecessor knows its own.
void MemoryForwarding::phi_loads()
{
	c_.entry_block_of(forward_memory, !changed_);
	lists_.assign(body_.blocks.size(), std::make_pair(0u, 0u));
	list_arena_.clear();
	writes_.assign(body_.blocks.size(), 0);
	headers_.assign(body_.blocks.size(), 0);
	for (BlockId b : body_.layout)
	{
		InstId prev = kNoId;
		// Whether an instruction before the current one may write memory.
		bool written = false;
		for (InstId i = body_.blocks[b].first; i != kNoId;)
		{
			const InstId next = body_.instructions[i].next;
			const Instruction& load = body_.instructions[i];
			bool rewritten = false;
			if (load.op == Opcode::Load && (load.flags & IF_VOLATILE) == 0 &&
				(load.type.is_integer() ? load.type.kind() != TypeKind::I128
										: load.type.is_pointer() || load.type.kind() == TypeKind::F32 ||
							load.type.kind() == TypeKind::F64) &&
				(cfg_.flags[b] & (BF_HANDLER | BF_ADDRESS)) == 0 && !written)
			{
				Value address = load.ops[0];
				for (unsigned step = 0; step < 3 && address.is(ValueKind::Temp); ++step)
				{
					const InstId def = body_.temps[address.index].def;
					if (def == kNoId || body_.instructions[def].op != Opcode::Copy)
						break;
					address = body_.instructions[def].ops[0];
				}
				const InstId def = address.is(ValueKind::Temp) ? body_.temps[address.index].def : kNoId;
				const bool phi_address = def != kNoId && body_.instructions[def].op == Opcode::Phi &&
					c_.block_of.size() > def && c_.block_of[def] == b;
				rewritten = phi_address       ? phi_load(b, prev, i, def) || pre_load(b, prev, i)
					: cfg_.pred_count(b) == 1 ? chain_header(b) != kNoId && chain_load(b, prev, i)
											  : pre_load(b, prev, i);
			}
			if (!rewritten)
			{
				prev = i;
				// (A rewritten load writes nothing.)
				const Instruction& inst = body_.instructions[i];
				written = written ||
					(inst.op != Opcode::Phi && inst.op != Opcode::Load &&
						(may_write_memory(c_.program, inst) || inst.op == Opcode::Store));
			}
			else
			{
				lists_[b].second = 0; // the block changed
				prev = next == kNoId ? kNoId : previous_in_block(body_, b, next);
			}
			i = next;
		}
	}
	place_edge_loads();
}

// Each edge's instructions on a new block between the two, before the join
// in layout; the join's phis name it in the predecessor's place.
void MemoryForwarding::place_edge_loads()
{
	if (edge_loads_.empty())
		return;
	std::stable_sort(edge_loads_.begin(), edge_loads_.end(),
		[](const EdgeLoad& a, const EdgeLoad& b) { return a.join != b.join ? a.join < b.join : a.pred < b.pred; });
	for (size_t k = 0; k < edge_loads_.size();)
	{
		const BlockId pred = edge_loads_[k].pred, join = edge_loads_[k].join;
		const BlockId at = append_block(body_, BlockKind::Split);
		InstId tail = kNoId;
		for (; k < edge_loads_.size() && edge_loads_[k].pred == pred && edge_loads_[k].join == join; ++k)
		{
			insert_after(body_, at, tail, edge_loads_[k].inst);
			tail = edge_loads_[k].inst;
		}
		Instruction jump = make_instruction(Opcode::Jump, Type::scalar(TypeKind::Void));
		jump.ops[0] = Value::block(join);
		jump.location = body_.instructions[tail].location;
		insert_after(body_, at, tail, append_instruction(body_, jump));
		body_.layout.insert(std::find(body_.layout.begin(), body_.layout.end(), join), at);
		for_each_successor(body_, body_.instructions[body_.blocks[pred].last], [&](BlockId& t) {
			if (t == join)
				t = at;
		});
		rename_phi_incoming(body_, join, pred, at);
	}
	edge_loads_.clear();
	c_.invalidate_cfg();
	c_.invalidate_block_of();
}

std::pair<uint32_t, uint32_t> MemoryForwarding::block_list(BlockId block)
{
	std::pair<uint32_t, uint32_t>& list = lists_[block];
	if (list.second == 0)
	{
		list.first = static_cast<uint32_t>(list_arena_.size());
		for (InstId i = body_.blocks[block].first; i != kNoId; i = body_.instructions[i].next)
			list_arena_.push_back(i);
		list.second = static_cast<uint32_t>(list_arena_.size()) - list.first;
	}
	return list;
}

bool MemoryForwarding::phi_load(BlockId block, InstId prev, InstId id, InstId phi_id)
{
	const Instruction phi = body_.instructions[phi_id];
	const Type type = body_.instructions[id].type;
	std::vector<Value> pairs;
	for (uint32_t k = 0; k < phi.extra_count; k += 2)
	{
		const BlockId pred = body_.operands[phi.extra_first + k].index;
		const Value v = value_at_end(
			pred, body_.operands[phi.extra_first + k + 1], type, (body_.instructions[id].flags & IF_TYPED) != 0);
		if (v.is(ValueKind::None))
			return false;
		pairs.push_back(Value::block(pred));
		pairs.push_back(v);
	}
	replace_with_phi(block, prev, id, pairs);
	return true;
}

// Partial redundancy of a load at a join (pre_load), before anything in
// its block writes memory, of an address available in every predecessor:
// when some predecessors know the location's value at their end and each
// of the others only jumps to the join, those others load it last (the
// load runs at most as often as before on every path) and a phi of the
// values replaces it. A loop header's load becomes the preheader's and the
// latch's store; a reload after a slow-path call stays on that path only.
// A join has at most this many predecessors.
const uint32_t kPreLoadPreds = 8;
const unsigned kPreLoadEdges = 1;

// A load in a block with one predecessor (chain_load), before anything in
// its block writes memory: when the chain of single predecessors above it
// reaches a join without passing a write of the location (at most
// kChainBlocks blocks, kPhiLoadScan instructions), the load reads the
// location's value on entry to that join, and when every predecessor of
// the join knows that value at its end, a phi of theirs at the join
// replaces the load. No load is inserted: a loop header's body reads the
// preheader's value and the latch's reload after its call, through the
// phi, without a load of its own; a load that is not anticipated at the
// join stays.
const unsigned kChainBlocks = 3;

// block_writes' bits.
const uint8_t kWritesKnown = 1;  // built
const uint8_t kWritesStore = 2;  // a store, object copy or fill
const uint8_t kWritesOpaque = 4; // another writer (a call): everything but a private slot

uint8_t MemoryForwarding::block_writes(BlockId block)
{
	uint8_t& w = writes_[block];
	if (w == 0)
	{
		w = kWritesKnown;
		for (InstId i = body_.blocks[block].first; i != kNoId; i = body_.instructions[i].next)
		{
			const Instruction& inst = body_.instructions[i];
			if (inst.op == Opcode::Store || inst.op == Opcode::CopyObject || inst.op == Opcode::ZeroInit)
				w |= kWritesStore;
			else if (inst.op != Opcode::Load && inst.op != Opcode::Phi && may_write_memory(c_.program, inst))
				w |= kWritesOpaque;
		}
	}
	return w;
}

// The chain of single predecessors above `block` (at most kChainBlocks,
// no handler), the join last; its length, 0 when it reaches no join.
static unsigned chain_above(const Cfg& cfg, BlockId block, BlockId chain[kChainBlocks])
{
	unsigned length = 0;
	for (BlockId b = cfg.preds[cfg.pred_first[block]];; b = cfg.preds[cfg.pred_first[b]])
	{
		if (length == kChainBlocks || (cfg.flags[b] & (BF_HANDLER | BF_ADDRESS)) != 0 || b == block)
			return 0;
		chain[length++] = b;
		const uint32_t preds = cfg.pred_count(b);
		if (preds >= 2)
			return length;
		if (preds == 0)
			return 0;
	}
}

BlockId MemoryForwarding::chain_header(BlockId block)
{
	uint32_t& cached = headers_[block];
	if (cached == 0)
	{
		BlockId chain[kChainBlocks];
		const unsigned length = chain_above(cfg_, block, chain);
		BlockId join = length == 0 ? kNoId : chain[length - 1];
		if (join != kNoId && (cfg_.pred_count(join) > kPreLoadPreds || join == cfg_.rpo[0]))
			join = kNoId;
		// A loop header (a predecessor it dominates): the shape that pays.
		bool header = false;
		if (join != kNoId)
			for (uint32_t k = cfg_.pred_first[join]; k < cfg_.pred_first[join + 1] && !header; ++k)
				header = cfg_.dominates(join, cfg_.preds[k]);
		cached = header ? join + 2 : 1;
	}
	return cached == 1 ? kNoId : cached - 2;
}

bool MemoryForwarding::chain_load(BlockId block, InstId prev, InstId id)
{
	BlockId chain[kChainBlocks];
	const unsigned length = chain_above(cfg_, block, chain);
	const BlockId join = chain[length - 1]; // chain_header(block)
	const Instruction load = body_.instructions[id];
	const Value address = load.ops[0];
	const Type type = load.type;
	const bool typed = (load.flags & IF_TYPED) != 0;
	const AddressFacts want = facts_of(address);
	const bool private_slot = want.base == ValueKind::Slot && !escaped_[want.index];
	// The location must be the same one on every path into the join: its
	// base (the address itself when nothing is known of it) is defined
	// strictly above the join; or it is the join's own phi, which names
	// on each edge the object that edge brings (the predecessor then
	// answers for the location at its own offset from that object).
	InstId base_phi = kNoId;
	if (want.base != ValueKind::Slot && want.base != ValueKind::Symbol)
	{
		const Value base = want.base == ValueKind::Temp ? Value::temp(want.index) : address;
		if (base.is(ValueKind::Temp))
		{
			const InstId def = body_.temps[base.index].def;
			if (def != kNoId &&
				(def >= c_.block_of.size() || c_.block_of[def] == kNoId || !cfg_.dominates(c_.block_of[def], join)))
				return false;
			if (def != kNoId && c_.block_of[def] == join)
			{
				if (body_.instructions[def].op != Opcode::Phi || want.base != ValueKind::Temp)
					return false;
				base_phi = def;
			}
		}
	}
	// Nothing on the chain (the join included) writes the location.
	const Key key = key_of(want, address, type);
	unsigned budget = kPhiLoadScan;
	for (unsigned k = 0; k < length; ++k)
	{
		const uint8_t w = block_writes(chain[k]);
		if ((w & kWritesOpaque) != 0 && !private_slot)
			return false;
		if ((w & (kWritesStore | kWritesOpaque)) == 0)
			continue;
		for (InstId i = body_.blocks[chain[k]].first; i != kNoId; i = body_.instructions[i].next)
		{
			const Instruction& inst = body_.instructions[i];
			if (budget-- == 0 || (may_write_memory(c_.program, inst) && may_clobber(inst, key, want, type, typed)))
				return false;
		}
	}
	// The forward edges first: a location unknown on entry to the loop
	// (most of them) is settled by one short scan, without the search
	// back through the body that a latch usually loses to a call.
	const uint32_t first = cfg_.pred_first[join], count = cfg_.pred_count(join);
	Value known[kPreLoadPreds];
	for (unsigned pass = 0; pass < 2; ++pass)
		for (uint32_t k = 0; k < count; ++k)
		{
			const BlockId pred = cfg_.preds[first + k];
			if (cfg_.dominates(join, pred) != (pass == 1))
				continue;
			if (base_phi == kNoId)
				known[k] = value_at_end(pred, address, type, typed);
			else
			{
				const Value in = phi_incoming(body_, body_.instructions[base_phi], pred);
				AddressFacts f = facts_of(in);
				if (f.base == ValueKind::None)
				{
					if (!in.is(ValueKind::Temp))
						return false;
					f.base = ValueKind::Temp;
					f.index = in.index;
				}
				f.offset += want.offset;
				known[k] = value_at_end(pred, key_of(f, in, type), f, type, typed);
			}
			if (known[k].is(ValueKind::None))
				return false;
		}
	std::vector<Value> pairs;
	for (uint32_t k = 0; k < count; ++k)
	{
		pairs.push_back(Value::block(cfg_.preds[first + k]));
		pairs.push_back(known[k]);
	}
	// The phi joins the load's block's chain at its head: it dominates
	// every use of the load.
	unlink_after(body_, block, prev, id);
	place_phi(join, load.result, type, pairs);
	lists_[join].second = 0;
	return true;
}

bool MemoryForwarding::pre_load(BlockId block, InstId prev, InstId id)
{
	const Instruction load = body_.instructions[id];
	const uint32_t preds = cfg_.pred_count(block);
	if (preds < 2 || preds > kPreLoadPreds || block == cfg_.rpo[0])
		return false;
	// The address: available at the join, or a constant step (index, addr)
	// from one, which a predecessor recomputes.
	auto available = [&](Value v) {
		if (!v.is(ValueKind::Temp))
			return v.is(ValueKind::Slot) || v.is(ValueKind::Symbol);
		const InstId def = body_.temps[v.index].def;
		return def == kNoId ||
			(def < c_.block_of.size() && c_.block_of[def] != kNoId && c_.block_of[def] != block &&
				cfg_.dominates(c_.block_of[def], block));
	};
	// A copy of a pointer (`copy nonnull` of an element's address) names the
	// location its source names: the step or phi is behind it.
	Value address = load.ops[0];
	for (unsigned copies = 0; copies < 4 && address.is(ValueKind::Temp) && !available(address); ++copies)
	{
		const InstId d = body_.temps[address.index].def;
		if (d == kNoId || body_.instructions[d].op != Opcode::Copy || !body_.instructions[d].type.is_pointer() ||
			!body_.instructions[d].ops[0].is(ValueKind::Temp) ||
			!body_.temps[body_.instructions[d].ops[0].index].type.is_pointer())
			break;
		address = body_.instructions[d].ops[0];
	}
	InstId step = kNoId;
	// Or one of the join's phis of pointers (through copies), or a constant
	// step from one: each predecessor answers for (and recomputes) the
	// location at that step from its own input.
	InstId base_phi = kNoId;
	auto join_phi = [&](Value v) {
		for (unsigned copies = 0; copies < 4 && v.is(ValueKind::Temp) && v.index >= body_.parameter_count &&
			body_.temps[v.index].type.is_pointer();
			++copies)
		{
			const InstId d = body_.temps[v.index].def;
			if (d == kNoId || d >= c_.block_of.size() || c_.block_of[d] != block)
				break;
			if (body_.instructions[d].op == Opcode::Phi)
				return d;
			if (body_.instructions[d].op != Opcode::Copy)
				break;
			v = body_.instructions[d].ops[0];
		}
		return kNoId;
	};
	// A fixed location needs no address instruction when every predecessor
	// already knows its value. Keep unknown values here unless the ordinary
	// one-step path below can reproduce their load's address.
	bool fixed = false;
	if (!available(address))
	{
		if (!address.is(ValueKind::Temp))
			return false;
		base_phi = join_phi(address);
		step = base_phi == kNoId ? body_.temps[address.index].def : kNoId;
		const Instruction& def = body_.instructions[base_phi == kNoId ? step : base_phi];
		if (base_phi == kNoId &&
			!((def.op == Opcode::Index && def.ops[1].is(ValueKind::Integer)) || def.op == Opcode::Addr))
			return false;
		if (base_phi == kNoId && !available(def.ops[0]))
		{
			base_phi = def.op == Opcode::Index ? join_phi(def.ops[0]) : kNoId;
			if (base_phi == kNoId)
			{
				const AddressFacts at = facts_of(address);
				if (at.base != ValueKind::Slot && at.base != ValueKind::Symbol)
					return false;
				fixed = true;
				step = kNoId;
			}
		}
	}
	const AddressFacts want = facts_of(address);
	if (base_phi != kNoId && (want.base != ValueKind::Temp || want.index != body_.instructions[base_phi].result))
		return false;
	std::vector<Value> pairs;
	std::vector<BlockId> missing;
	unsigned edges = 0;
	for (uint32_t k = cfg_.pred_first[block]; k < cfg_.pred_first[block + 1]; ++k)
	{
		const BlockId pred = cfg_.preds[k];
		Value v = Value::none();
		if (base_phi == kNoId)
			v = value_at_end(pred, address, load.type, (load.flags & IF_TYPED) != 0);
		else
		{
			const Value in = phi_incoming(body_, body_.instructions[base_phi], pred);
			AddressFacts f = facts_of(in);
			if (f.base == ValueKind::None)
			{
				if (!in.is(ValueKind::Temp))
					return false;
				f.base = ValueKind::Temp;
				f.index = in.index;
			}
			f.offset += want.offset;
			v = value_at_end(pred, key_of(f, in, load.type), f, load.type, (load.flags & IF_TYPED) != 0);
		}
		if (v.is(ValueKind::None))
		{
			if (fixed && step == kNoId)
				return false;
			const InstId last = body_.blocks[pred].last;
			if ((cfg_.flags[pred] & BF_HANDLER) != 0 || last == kNoId)
				return false;
			// It only jumps here; or branches here and elsewhere, not around a
			// loop (the load then goes on that edge, at most kPreLoadEdges).
			const Instruction& term = body_.instructions[last];
			const bool edge = term.op == Opcode::Branch && !(term.ops[1] == term.ops[2]) &&
				!cfg_.dominates(block, pred) && ++edges <= kPreLoadEdges;
			if (!(cfg_.succ_count(pred) == 1 && term.op == Opcode::Jump) && !edge)
				return false;
			missing.push_back(pred);
		}
		pairs.push_back(Value::block(pred));
		pairs.push_back(v);
	}
	if (missing.size() == preds)
		return false;
	// Past an instruction that may unwind the load may not have run on the
	// edges its copies go to: they state no `typed` (lowir.md "Instruction
	// Facts").
	bool speculates = false;
	for (InstId i = body_.blocks[block].first; i != id && i != kNoId && !speculates; i = body_.instructions[i].next)
		speculates = may_unwind(c_.program, body_.instructions[i]);
	for (size_t k = 1; k < pairs.size(); k += 2)
	{
		if (!pairs[k].is(ValueKind::None))
			continue;
		const BlockId pred = pairs[k - 1].index;
		const BlockId edge = cfg_.succ_count(pred) == 1 ? kNoId : block;
		Value at_address = address;
		if (step != kNoId)
		{
			Instruction recompute = body_.instructions[step];
			if (base_phi != kNoId)
				recompute.ops[0] = phi_incoming(body_, body_.instructions[base_phi], pred);
			at_address = append_before_jump(pred, recompute, edge);
			if (base_phi != kNoId)
			{
				// The incoming pointer can already include the loop's stride.
				// Describe the translated address, not the step from the phi.
				AddressFacts f = facts_of(recompute.ops[0]);
				f.offset += want.offset;
				address_[at_address.index] = f;
			}
		}
		else if (base_phi != kNoId)
			at_address = phi_incoming(body_, body_.instructions[base_phi], pred);
		Instruction copy = load;
		copy.ops[0] = at_address;
		if (speculates)
			copy.flags &= static_cast<uint8_t>(~IF_TYPED);
		pairs[k] = append_before_jump(pred, copy, edge);
	}
	replace_with_phi(block, prev, id, pairs);
	return true;
}

// A copy of `inst` (taken by value: appending moves the instructions)
// with a fresh result, before `block`'s final jump; or, with a `join` the
// block branches to, kept for that edge's own block (place_edge_loads).
Value MemoryForwarding::append_before_jump(BlockId block, Instruction copy, BlockId join)
{
	const TempId original = copy.result;
	copy.next = kNoId;
	const InstId at = append_instruction(body_, copy);
	const TempId result = append_temp(body_, body_.temps[original].type, at);
	body_.instructions[at].result = result;
	// The same address as the original (escapes' facts).
	if (original < address_.size())
	{
		address_.resize(result + 1, AddressFacts());
		address_[result] = address_[original];
	}
	if (join != kNoId)
	{
		edge_loads_.push_back(EdgeLoad{ block, join, at });
		return Value::temp(result);
	}
	insert_after(body_, block, previous_in_block(body_, block, body_.blocks[block].last), at);
	if (c_.block_of.size() <= at)
		c_.block_of.resize(at + 1, kNoId);
	c_.block_of[at] = block;
	c_.invalidate_block_of();
	lists_[block].second = 0;
	return Value::temp(result);
}

void MemoryForwarding::replace_with_phi(BlockId block, InstId prev, InstId id, const std::vector<Value>& pairs)
{
	const Type type = body_.instructions[id].type;
	const TempId result = body_.instructions[id].result;
	unlink_after(body_, block, prev, id);
	place_phi(block, result, type, pairs);
}

// A phi of `pairs` defining `result` at the head of `block` (in place of
// the load that defined it, unlinked by the caller).
void MemoryForwarding::place_phi(BlockId block, TempId result, Type type, const std::vector<Value>& pairs)
{
	Instruction merged = make_instruction(Opcode::Phi, type);
	merged.extra_first = append_operands(body_, pairs.data(), static_cast<uint32_t>(pairs.size()));
	merged.extra_count = static_cast<uint32_t>(pairs.size());
	merged.result = result;
	const InstId m = append_instruction(body_, merged);
	body_.temps[result].def = m;
	insert_after(body_, block, kNoId, m);
	if (c_.block_of.size() <= m)
		c_.block_of.resize(m + 1, kNoId);
	c_.block_of[m] = block;
	c_.invalidate_block_of();
	++c_.stats.loads_reused;
	changed_ = true;
}

} // namespace

bool forward_memory(FunctionContext& context)
{
	static MemoryForwarding::Pool pool;
	MemoryForwarding pass(context);
	pass.exchange(pool);
	const bool changed = pass.run();
	pass.exchange(pool);
	// A reused value may be defined later in layout than the load it
	// replaced (it dominates it).
	if (changed)
		restore_definition_order(context);
	return changed;
}

} // namespace opt
