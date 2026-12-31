#include "native/select/for_each_inst.h"
#include "native/select/function_selector.h"

#include <algorithm>
#include <stdexcept>
#include <string>

#include "native/select/operand_roles.h"

// Per-function analysis ahead of selection: the reachable CFG, slots whose
// stores are dead or whose one entry store can stand for every load, value
// aliases (constants, representation-preserving copies, zero indexes),
// use counts and dead pure values, then the placement facts the allocator
// consumes: defining positions, last uses within the defining block, values
// that need a frame home, lazily folded addresses, loads folded into their
// sole adjacent consumer and compares fused into the following branch.
namespace native {

using lowir::BlockId;
using lowir::Instruction;
using lowir::kNoId;
using lowir::Literal;
using lowir::Opcode;
using lowir::Type;
using lowir::TypeKind;
using lowir::Value;
using lowir::ValueKind;

FunctionSelector::FunctionSelector(const lowir::Program& program, SelectStats& stats) : program_(program), stats_(stats)
{}

void FunctionSelector::reset(lowir::SymbolId symbol, Function& out)
{
	loop_facts_ready_ = false;
	wide_parts_.clear();
	incoming_words_.clear();
	incoming_origin_.clear();
	assembly_plans_.clear();
	const lowir::Symbol& sym = program_.symbols[symbol];
	const lowir::Function& function = program_.functions[sym.detail];
	body_ = function.body.get();
	signature_ = &program_.signatures[function.signature];
	symbol_ = symbol;
	out_ = &out;
	out.clear();
	out.symbol = symbol;
	const lowir::FunctionBody& body = *body_;
	blocks_.assign(body.layout.size(), BlockInfo());
	block_insts_.clear();
	layout_of_.assign(body.blocks.size(), kNoId);
	succ_first_.assign(body.layout.size() + 1, 0);
	succs_.clear();
	edges_.clear();
	phi_inputs_.reset(body.instructions.size());
	temps_.assign(body.temps.size(), TempInfo());
	alias_.assign(body.temps.size(), Value::none());
	addrs_.clear();
	pos_.assign(body.instructions.size(), -1);
	inst_block_.assign(body.instructions.size(), kNoId);
	marks_.assign(body.instructions.size(), 0);
	call_layouts_.reset(body.instructions.size());
	slot_state_.assign(body.slots.size(), SS_UNUSED);
	slot_value_.assign(body.slots.size(), Value::none());
	slot_store_.assign(body.slots.size(), kNoId);
	slot_blocks_.clear();
	landing_sites_.clear();
	slot_offset_.assign(body.slots.size(), 0);
	extra_literals_.clear();
	for (unsigned i = 0; i < 32; ++i)
		owner_[i] = kNoId;
	occupied_ = pinned_ = used_callee_saved_ = 0;
	frame_size_ = 0;
	frame_objects_.clear();
	frame_pinned_ = false;
	returns_twice_ = false;
	frame_addressed_ = false;
	block_ = 0;
	position_ = 0;
	location_ = 0;
	sret_home_ = 0;
	va_save_area_ = 0;
	named_gprs_ = named_xmms_ = named_stack_ = 0;
	needs_scratch_area_ = false;
	out.locations = body.locations;
}

lowir::Value FunctionSelector::resolve(Value value) const
{
	while (value.kind == ValueKind::Temp && alias_[value.index].kind != ValueKind::None)
		value = alias_[value.index];
	return value;
}

Type FunctionSelector::type_of(Value value) const
{
	if (value.kind == ValueKind::Temp)
		return body_->temps[value.index].type;
	return Type::scalar(TypeKind::Ptr);
}

const Literal& FunctionSelector::literal(Value value) const
{
	const uint32_t pool = static_cast<uint32_t>(body_->literals.size());
	return value.index < pool ? body_->literals[value.index] : extra_literals_[value.index - pool];
}

Value FunctionSelector::add_literal(const Literal& bits)
{
	extra_literals_.push_back(bits);
	return Value::make(ValueKind::Integer, static_cast<uint32_t>(body_->literals.size() + extra_literals_.size() - 1));
}

// Whether an instruction handles a floating value: its type, an operand, or
// the parameters or result of the signature it calls.
void FunctionSelector::build_cfg()
{
	const lowir::FunctionBody& body = *body_;
	const uint32_t n = static_cast<uint32_t>(body.layout.size());
	for (uint32_t b = 0; b < n; ++b)
	{
		blocks_[b].id = body.layout[b];
		layout_of_[body.layout[b]] = b;
	}
	std::vector<uint32_t>& handlers = handlers_;
	std::vector<uint32_t>& handler_first = handler_first_;
	handlers.clear();
	handler_first.assign(n + 1, 0);
	// Distinct successors in CSR form; `added` marks those of block b.
	std::vector<uint32_t> added(n, kNoId);
	for (uint32_t b = 0; b < n; ++b)
	{
		handler_first[b] = static_cast<uint32_t>(handlers.size());
		succ_first_[b] = static_cast<uint32_t>(succs_.size());
		const lowir::Block& block = body.blocks[blocks_[b].id];
		int32_t pos = 0;
		for (lowir::InstId i = block.first; i != kNoId; i = body.instructions[i].next)
		{
			const Instruction& inst = body.instructions[i];
			pos_[i] = pos++;
			inst_block_[i] = b;
			if (pos == 1 && inst.op == Opcode::Phi)
				blocks_[b].has_phi = true;
			if ((inst.op == Opcode::EhTry || inst.op == Opcode::EhCleanup) && inst.ops[0].kind == ValueKind::Block)
				handlers.push_back(layout_of_[inst.ops[0].index]);
		}
		blocks_[b].count = static_cast<uint32_t>(pos);
		if (block.last == kNoId)
			continue;
		const Instruction& term = body.instructions[block.last];
		auto add = [&](BlockId target) {
			const uint32_t s = layout_of_[target];
			if (added[s] != b)
			{
				added[s] = b;
				succs_.push_back(s);
			}
		};
		if (term.op == Opcode::Jump)
			add(term.ops[0].index);
		else if (term.op == Opcode::Branch)
		{
			add(term.ops[1].index);
			add(term.ops[2].index);
		}
		else if (term.op == Opcode::Switch)
		{
			add(term.ops[1].index);
			for (uint32_t k = 1; k < term.extra_count; k += 2)
				add(body.operands[term.extra_first + k].index);
		}
		else if (term.op == Opcode::IndirectJump)
			for (uint32_t k = 0; k < term.extra_count; ++k)
				add(body.operands[term.extra_first + k].index);
	}
	handler_first[n] = static_cast<uint32_t>(handlers.size());
	succ_first_[n] = static_cast<uint32_t>(succs_.size());
	if (n == 0)
		return;
	std::vector<uint32_t> work(1, 0);
	blocks_[0].reachable = true;
	for (const lowir::CodeLabel& label : body.code_labels)
		if (!blocks_[layout_of_[label.block]].reachable)
		{
			blocks_[layout_of_[label.block]].reachable = true;
			work.push_back(layout_of_[label.block]);
		}
	while (!work.empty())
	{
		const uint32_t b = work.back();
		work.pop_back();
		auto visit = [&](uint32_t s) {
			if (!blocks_[s].reachable)
			{
				blocks_[s].reachable = true;
				work.push_back(s);
			}
		};
		for (uint32_t k = succ_first_[b]; k < succ_first_[b + 1]; ++k)
			visit(succs_[k]);
		for (uint32_t k = handler_first[b]; k < handler_first[b + 1]; ++k)
		{
			blocks_[handlers[k]].handler = true;
			visit(handlers[k]);
		}
	}
	for (uint32_t b = 0; b < n; ++b)
	{
		if (!blocks_[b].reachable)
			continue;
		// Materialize each reachable list just once. Selection preserves
		// the LowIR instruction order even when it prunes a host EH block.
		blocks_[b].first = static_cast<uint32_t>(block_insts_.size());
		for (lowir::InstId i = body.blocks[blocks_[b].id].first; i != kNoId; i = body.instructions[i].next)
		{
			marks_[i] |= IM_REACHABLE;
			block_insts_.push_back(i);
		}
	}
	reachable_preds();
}

// Each block's reachable predecessors: their count and CSR lists.
void FunctionSelector::reachable_preds()
{
	const uint32_t n = static_cast<uint32_t>(blocks_.size());
	for (uint32_t b = 0; b < n; ++b)
		blocks_[b].preds = 0;
	for (uint32_t b = 0; b < n; ++b)
		if (blocks_[b].reachable)
			for (uint32_t k = succ_first_[b]; k < succ_first_[b + 1]; ++k)
				++blocks_[succs_[k]].preds;
	preds_first_.assign(n + 1, 0);
	for (uint32_t b = 0; b < n; ++b)
		preds_first_[b + 1] = preds_first_[b] + blocks_[b].preds;
	preds_.assign(preds_first_[n], 0);
	std::vector<uint32_t> fill(preds_first_.begin(), preds_first_.end() - 1);
	for (uint32_t b = 0; b < n; ++b)
		if (blocks_[b].reachable)
			for (uint32_t k = succ_first_[b]; k < succ_first_[b + 1]; ++k)
				preds_[fill[succs_[k]]++] = b;
}

// ---------------------------------------------------------------------------
// Slots

void FunctionSelector::analyze_slots()
{
	const lowir::FunctionBody& body = *body_;
	const size_t count = body.slots.size();
	if (count == 0)
		return;
	std::vector<uint32_t> loads(count, 0);
	std::vector<uint32_t> stores(count, 0);
	std::vector<uint8_t> escaped(count, 0);
	std::vector<uint8_t> stored_in_entry(count, 0);
	const bool entry_has_preds = blocks_.empty() || blocks_[0].preds != 0;
	// (For share_frame_slots: a slot's blocks once each, a block's sites.)
	std::vector<uint32_t> named_in(level_ >= 1 ? count : 0, kNoId);
	auto name = [&](uint32_t s, uint32_t b) {
		if (level_ >= 1 && named_in[s] != b)
		{
			named_in[s] = b;
			slot_blocks_.push_back(std::make_pair(s, b));
		}
	};
	const bool sites = level_ >= 1 && eh_model_ == EhModel::Host && !eh_.eh_sites_.empty();
	for_each_inst([&](uint32_t id, uint32_t b) {
		const Instruction& inst = body.instructions[id];
		const bool is_volatile = (inst.flags & lowir::IF_VOLATILE) != 0;
		if (sites && eh_.eh_sites_[id] != 0)
			landing_sites_.push_back(std::make_pair(b, id));
		if (inst.op == Opcode::Load && inst.ops[0].kind == ValueKind::Slot)
		{
			const uint32_t s = inst.ops[0].index;
			name(s, b);
			slot_state_[s] = SS_NORMAL;
			++loads[s];
			if (is_volatile || inst.type != body.slots[s].type || (b == 0 && !stored_in_entry[s]))
				escaped[s] = 1;
			return;
		}
		if (inst.op == Opcode::Store && inst.ops[1].kind == ValueKind::Slot)
		{
			const uint32_t s = inst.ops[1].index;
			name(s, b);
			slot_state_[s] = SS_NORMAL;
			++stores[s];
			if (b == 0)
				stored_in_entry[s] = 1;
			if (stores[s] == 1 && b == 0)
				slot_store_[s] = id;
			else
				slot_store_[s] = kNoId;
			if (is_volatile || inst.type != body.slots[s].type)
				escaped[s] = 2;
			if (inst.ops[0].kind == ValueKind::Slot)
			{
				name(inst.ops[0].index, b);
				escaped[inst.ops[0].index] = 1;
			}
			return;
		}
		native::for_each_operand(body, inst, [&](Value v, OperandRole) {
			if (v.kind == ValueKind::Slot)
			{
				name(v.index, b);
				slot_state_[v.index] = SS_NORMAL;
				escaped[v.index] = 1;
			}
		});
	});
	// Unoptimized source debugging keeps named objects in their actual slots.
	// Generated slots and optimized compilations retain the usual promotion.
	if (level_ == 0 && program_.debug && symbol_ < program_.debug->functions.size())
		for (const lowir::DebugLocal& local : program_.debug->functions[symbol_].locals)
			if (local.slot < count)
			{
				escaped[local.slot] = 1;
				slot_state_[local.slot] = SS_NORMAL;
			}
	for (uint32_t s = 0; s < count; ++s)
	{
		if (slot_state_[s] == SS_UNUSED || escaped[s] == 1)
			continue;
		const Type type = body.slots[s].type;
		const bool scalar = type.is_integer()
			? type.kind() != TypeKind::I128
			: (type.is_pointer() || type.kind() == TypeKind::F32 || type.kind() == TypeKind::F64);
		// The stored value stands for the loads only when it is the slot's
		// value as stored: a temporary of a compatible type (a store
		// converts others implicitly), not another slot read later.
		const Value stored = slot_store_[s] != kNoId ? body.instructions[slot_store_[s]].ops[0] : Value::none();
		const bool stands_for = stored.kind != ValueKind::Slot &&
			(stored.kind != ValueKind::Temp || alias_compatible(type, body.temps[stored.index].type));
		if (loads[s] == 0 && escaped[s] == 0)
			slot_state_[s] = SS_DEAD;
		else if (escaped[s] == 0 && stores[s] == 1 && slot_store_[s] != kNoId && !entry_has_preds && scalar &&
			stands_for)
		{
			slot_state_[s] = SS_PROMOTED;
			slot_value_[s] = body.instructions[slot_store_[s]].ops[0];
			marks_[slot_store_[s]] |= IM_DEAD;
			++stats_.promoted_slots;
			continue;
		}
		else
			continue;
		++stats_.dead_slots;
	}
	for_each_inst([&](uint32_t id, uint32_t) {
		const Instruction& inst = body.instructions[id];
		if (inst.op == Opcode::Store && inst.ops[1].kind == ValueKind::Slot &&
			slot_state_[inst.ops[1].index] == SS_DEAD)
			marks_[id] |= IM_DEAD;
	});
}

// ---------------------------------------------------------------------------
// Aliases

// True if every normalized register value of type `from` is also the
// normalized value of the same low bits read as `to` (registers hold
// narrow integers sign- or zero-extended to 64 bits per their type).
bool FunctionSelector::alias_compatible(Type to, Type from) const
{
	if (to == from)
		return true;
	const TypeKind t = to.kind();
	const TypeKind f = from.kind();
	const bool t_int = to.is_integer() || to.is_pointer();
	const bool f_int = from.is_integer() || from.is_pointer();
	if (!t_int || !f_int || t == TypeKind::I128 || f == TypeKind::I128)
		return false;
	const unsigned tb = to.is_pointer() ? 64 : lowir::integer_bits(t);
	const unsigned fb = from.is_pointer() ? 64 : lowir::integer_bits(f);
	if (f == TypeKind::I1)
		return true;
	if (tb == 64)
		return true;
	if (tb <= fb)
		return false;
	// Widening within 64 bits: a zero-extended source fits any wider type,
	// a sign-extended one only a wider signed type.
	if (!signed_narrow(f))
		return true;
	return signed_narrow(t);
}

namespace {

// `bits` read at integer type `kind`: wrapped and extended per the kind.
Literal normalize_literal(TypeKind kind, Literal bits)
{
	switch (kind)
	{
	case TypeKind::I1:
		bits.low &= 1;
		bits.high = 0;
		break;
	case TypeKind::I8:
		bits.low = static_cast<uint64_t>(static_cast<int64_t>(static_cast<int8_t>(bits.low)));
		break;
	case TypeKind::U8:
		bits.low &= 0xff;
		break;
	case TypeKind::I16:
		bits.low = static_cast<uint64_t>(static_cast<int64_t>(static_cast<int16_t>(bits.low)));
		break;
	case TypeKind::U16:
		bits.low &= 0xffff;
		break;
	case TypeKind::I32:
		bits.low = static_cast<uint64_t>(static_cast<int64_t>(static_cast<int32_t>(bits.low)));
		break;
	case TypeKind::U32:
		bits.low &= 0xffffffffu;
		break;
	default:
		return bits;
	}
	bits.high = static_cast<int64_t>(bits.low) < 0 ? ~0ull : 0;
	return bits;
}

} // namespace

// Machine operands that are entirely literal need no run-time arithmetic,
// including at the baseline level. Stay within register-width integers;
// leave division and out-of-range shifts to their ordinary selection.
Value FunctionSelector::literal_operation(const Instruction& inst)
{
	if (!inst.type.is_integer() || inst.type.kind() == TypeKind::I128)
		return Value::none();
	const Value a = resolve(inst.ops[0]);
	if (a.kind != ValueKind::Integer)
		return Value::none();
	uint64_t value = literal(a).low;
	if (inst.op == Opcode::Unary)
	{
		switch (static_cast<lowir::UnaryOp>(inst.sub))
		{
		case lowir::UnaryOp::Neg:
			value = 0 - value;
			break;
		case lowir::UnaryOp::BitNot:
			value = ~value;
			break;
		default:
			return Value::none();
		}
	}
	else if (inst.op == Opcode::Binary)
	{
		const Value b = resolve(inst.ops[1]);
		if (b.kind != ValueKind::Integer)
			return Value::none();
		const uint64_t right = literal(b).low;
		const unsigned width = lowir::integer_bits(inst.type.kind());
		const uint64_t mask = width == 64 ? ~uint64_t(0) : (uint64_t(1) << width) - 1;
		switch (static_cast<lowir::BinaryOp>(inst.sub))
		{
		case lowir::BinaryOp::Add:
			value += right;
			break;
		case lowir::BinaryOp::Sub:
			value -= right;
			break;
		case lowir::BinaryOp::Mul:
			value *= right;
			break;
		case lowir::BinaryOp::And:
			value &= right;
			break;
		case lowir::BinaryOp::Or:
			value |= right;
			break;
		case lowir::BinaryOp::Xor:
			value ^= right;
			break;
		case lowir::BinaryOp::Shl:
			if (right >= width)
				return Value::none();
			value <<= right;
			break;
		case lowir::BinaryOp::UShr:
			if (right >= width)
				return Value::none();
			value = (value & mask) >> right;
			break;
		case lowir::BinaryOp::Shr:
			if (right >= width)
				return Value::none();
			value = static_cast<uint64_t>((static_cast<int64_t>(value << (64 - width)) >> (64 - width)) >> right);
			break;
		default:
			return Value::none();
		}
	}
	else if (inst.op == Opcode::Convert)
	{
		const Type source = lowir::convert_source_type(inst);
		if (!source.is_integer() || source.kind() == TypeKind::I128)
			return Value::none();
		const unsigned width = lowir::integer_bits(source.kind());
		switch (static_cast<lowir::ConvertOp>(inst.sub))
		{
		case lowir::ConvertOp::SExt:
			value = static_cast<uint64_t>(static_cast<int64_t>(value << (64 - width)) >> (64 - width));
			break;
		case lowir::ConvertOp::ZExt:
			if (width != 64)
				value &= (uint64_t(1) << width) - 1;
			break;
		case lowir::ConvertOp::Trunc:
			break;
		default:
			return Value::none();
		}
	}
	else
		return Value::none();
	const Literal bits = { value, static_cast<int64_t>(value) < 0 ? ~uint64_t(0) : 0 };
	return add_literal(normalize_literal(inst.type.kind(), bits));
}

// True if the temp's value is 0 or 1: a compare or compare-exchange result
// or an i1 value.
bool FunctionSelector::known_boolean(uint32_t temp, unsigned depth) const
{
	const lowir::Temp& t = body_->temps[temp];
	if (t.def == kNoId || temp < body_->parameter_count)
		return false;
	const Instruction& def = body_->instructions[t.def];
	// A phi merging Booleans (0 or 1 literals, materialized Booleans) holds
	// one: `a || b` lowered as a merge.
	if (def.op == Opcode::Phi && depth < 4 && t.type.is_integer() && t.type.kind() != TypeKind::I128)
	{
		for (uint32_t k = 0; k + 1 < def.extra_count; k += 2)
		{
			const Value v = body_->operands[def.extra_first + k + 1];
			if (v.kind == ValueKind::Integer ? (literal(v).high != 0 || literal(v).low > 1)
											 : v.kind != ValueKind::Temp || !known_boolean(v.index, depth + 1))
				return false;
		}
		return def.extra_count != 0;
	}
	// So does a select of Booleans.
	if (def.op == Opcode::Select && depth < 4)
	{
		for (unsigned k = 1; k < 3; ++k)
		{
			const Value v = def.ops[k];
			if (v.kind == ValueKind::Integer ? (literal(v).high != 0 || literal(v).low > 1)
											 : v.kind != ValueKind::Temp || !known_boolean(v.index, depth + 1))
				return false;
		}
		return true;
	}
	// So does an and, an or or an xor of Booleans, from O1: two tests joined.
	if (level_ >= 1 && def.op == Opcode::Binary && depth < 4 && t.type.is_integer() && t.type.kind() != TypeKind::I128)
	{
		const lowir::BinaryOp joined = static_cast<lowir::BinaryOp>(def.sub);
		if (joined == lowir::BinaryOp::And || joined == lowir::BinaryOp::Or || joined == lowir::BinaryOp::Xor)
		{
			for (unsigned k = 0; k < 2; ++k)
			{
				const Value v = def.ops[k];
				if (v.kind == ValueKind::Integer ? (literal(v).high != 0 || literal(v).low > 1)
												 : v.kind != ValueKind::Temp || !known_boolean(v.index, depth + 1))
					return false;
			}
			return true;
		}
	}
	const Opcode op = def.op;
	return op == Opcode::Compare || op == Opcode::AtomicCompareExchange ||
		(t.type.kind() == TypeKind::I1 && op != Opcode::Call && op != Opcode::Load && op != Opcode::AtomicLoad);
}

namespace {

unsigned width_bits(TypeKind kind)
{
	switch (kind)
	{
	case TypeKind::I1:
		return 1;
	case TypeKind::I8:
	case TypeKind::U8:
		return 8;
	case TypeKind::I16:
	case TypeKind::U16:
		return 16;
	case TypeKind::I32:
	case TypeKind::U32:
		return 32;
	case TypeKind::I64:
		return 64;
	default:
		return 0;
	}
}

} // namespace

// O1+: the floating value whose representation `copy` takes with the sign
// bit cleared (`copy i64 x`, `and` with the mask, `copy f64`: fabs as
// lowered), or kNoId; `masked` is the mask's result.
uint32_t FunctionSelector::magnitude_source(const Instruction& copy, uint32_t& masked) const
{
	const lowir::FunctionBody& body = *body_;
	const TypeKind kind = copy.type.kind();
	if (kind != TypeKind::F32 && kind != TypeKind::F64)
		return kNoId;
	const Value bits = resolve(copy.ops[0]);
	auto defined_by = [&](Value v, Opcode op) -> const Instruction* {
		if (v.kind != ValueKind::Temp || v.index < body.parameter_count || body.temps[v.index].def == kNoId)
			return nullptr;
		const Instruction& def = body.instructions[body.temps[v.index].def];
		return def.op == op ? &def : nullptr;
	};
	const Instruction* mask = defined_by(bits, Opcode::Binary);
	if (mask == nullptr || static_cast<lowir::BinaryOp>(mask->sub) != lowir::BinaryOp::And ||
		!mask->type.is_integer() || width_bits(mask->type.kind()) != (kind == TypeKind::F32 ? 32u : 64u))
		return kNoId;
	const unsigned constant = mask->ops[0].kind == ValueKind::Integer ? 0 : 1;
	const Value limit = resolve(mask->ops[constant]);
	const uint64_t below_sign = kind == TypeKind::F32 ? 0x7fffffffull : 0x7fffffffffffffffull;
	if (limit.kind != ValueKind::Integer || literal(limit).high != 0 || literal(limit).low != below_sign)
		return kNoId;
	const Instruction* carrier = defined_by(resolve(mask->ops[1 - constant]), Opcode::Copy);
	if (carrier == nullptr)
		return kNoId;
	const Value source = resolve(carrier->ops[0]);
	if (source.kind != ValueKind::Temp || body.temps[source.index].type.kind() != kind)
		return kNoId;
	masked = bits.index;
	return source.index;
}

namespace {

bool truncates_integer(const Instruction& inst)
{
	return inst.op == Opcode::Convert && static_cast<lowir::ConvertOp>(inst.sub) == lowir::ConvertOp::Trunc &&
		inst.type.is_integer() && inst.type.kind() != TypeKind::I128 && inst.type.kind() != TypeKind::I1 &&
		lowir::convert_source_type(inst).is_integer() && lowir::convert_source_type(inst).kind() != TypeKind::I128;
}

} // namespace

namespace {

const size_t kExtendedWalk = 16;

} // namespace

// O1+: the narrow integer results no reader reads above their width. Such a
// value needs no extension; a truncation of one stands for its source.
// Reading the low bits alone: an add, sub, mul or left shift of the value's
// type (whose result is extended again), a divide at 32 bits, a store or
// compare of its type or narrower, a branch, a shift's count, a narrower
// truncation, an extension of a value that would extend its own (the
// extension extends the low bits again), a copy
// to the other sign, a return (the callers of a returned narrow value extend
// it; the psABI leaves the upper bits to them), a host word argument (the
// callee extends it likewise). What keeps upper bits passes its readers'
// needs to its operands: a phi, a copy, the arms of a select, an and, or or
// xor, and a `nowrap` add, sub, mul or shift, computed at 64 bits without
// being extended again. Any other reader needs the full register, as does a
// promoted slot's value (its store emits nothing; the slot's loads stand for
// the value and are read in full by their own readers).
void FunctionSelector::find_low_reads()
{
	const lowir::FunctionBody& body = *body_;
	low_read_.assign(level_ >= 1 ? temps_.size() : 0, 0);
	if (level_ < 1)
		return;
	for_each_inst([&](uint32_t id, uint32_t) {
		const Instruction& inst = body.instructions[id];
		if (!(marks_[id] & IM_DEAD) && inst.result != kNoId && narrow_integer(inst.type.kind()) &&
			inst.type.kind() != TypeKind::I1)
			low_read_[inst.result] = 1;
	});
	std::vector<uint32_t> full;
	auto read_in_full = [&](Value v) {
		if (v.kind == ValueKind::Temp && v.index < low_read_.size() && low_read_[v.index] != 0)
		{
			low_read_[v.index] = 0;
			full.push_back(v.index);
		}
	};
	// Per reader that passes on its needs, a list of the values it reads.
	struct Passed
	{
		uint32_t value;
		uint32_t next;
	};
	std::vector<Passed> passed;
	std::vector<uint32_t> first(temps_.size(), kNoId);
	auto read_as = [&](Value v, uint32_t reader) {
		if (v.kind != ValueKind::Temp || v.index >= low_read_.size() || low_read_[v.index] == 0)
			return;
		if (low_read_[reader] == 0)
		{
			read_in_full(v);
			return;
		}
		passed.push_back(Passed{ v.index, first[reader] });
		first[reader] = static_cast<uint32_t>(passed.size() - 1);
	};
	// Whether a narrow value reaches, through phis, select arms, copies and
	// bitwise operations, a wrapping add, sub, mul or left shift or a
	// negation: one that extends its result. (A load extends for nothing,
	// and a `nowrap` step is canonical at 64 bits.) Up to kExtendedWalk values.
	std::vector<uint32_t> walk;
	auto extended = [&](uint32_t temp) {
		walk.assign(1, temp);
		for (size_t n = 0; n < walk.size() && n < kExtendedWalk; ++n)
		{
			const uint32_t def = body.temps[walk[n]].def;
			if (walk[n] < body.parameter_count || def == kNoId)
				continue;
			const Instruction& d = body.instructions[def];
			auto visit = [&](Value x) {
				if (x.kind == ValueKind::Temp && std::find(walk.begin(), walk.end(), x.index) == walk.end())
					walk.push_back(x.index);
			};
			const lowir::BinaryOp op = static_cast<lowir::BinaryOp>(d.sub);
			if (d.op == Opcode::Binary && (d.flags & lowir::IF_NO_WRAP) == 0 &&
				(op == lowir::BinaryOp::Add || op == lowir::BinaryOp::Sub || op == lowir::BinaryOp::Mul ||
					op == lowir::BinaryOp::Shl))
				return true;
			if (d.op == Opcode::Unary && static_cast<lowir::UnaryOp>(d.sub) == lowir::UnaryOp::Neg)
				return true;
			if (d.op == Opcode::Phi)
				for (uint32_t k = 1; k < d.extra_count; k += 2)
					visit(body.operands[d.extra_first + k]);
			else if (d.op == Opcode::Select)
			{
				visit(d.ops[1]);
				visit(d.ops[2]);
			}
			else if (d.op == Opcode::Copy ||
				(d.op == Opcode::Binary &&
					(op == lowir::BinaryOp::And || op == lowir::BinaryOp::Or || op == lowir::BinaryOp::Xor)))
			{
				visit(d.ops[0]);
				if (d.op == Opcode::Binary)
					visit(d.ops[1]);
			}
		}
		return false;
	};
	for (uint32_t s = 0; s < slot_state_.size(); ++s)
		if (slot_state_[s] == SS_PROMOTED)
			read_in_full(slot_value_[s]);
	for_each_inst([&](uint32_t id, uint32_t) {
		const Instruction& inst = body.instructions[id];
		if (marks_[id] & IM_DEAD)
			return;
		if (inst.op == Opcode::Phi)
		{
			for (uint32_t k = 1; k < inst.extra_count; k += 2)
				read_as(body.operands[inst.extra_first + k], inst.result);
			return;
		}
		uint32_t position = 0;
		native::for_each_operand(body, inst, [&](Value v, OperandRole) {
			const uint32_t k = position++;
			if (v.kind != ValueKind::Temp || v.index >= low_read_.size() || low_read_[v.index] == 0)
				return;
			const TypeKind kind = body.temps[v.index].type.kind();
			const unsigned bits = width_bits(kind);
			const bool same = inst.type.kind() == kind;
			bool low = false, passes = false;
			switch (inst.op)
			{
			case Opcode::Copy:
				passes = same;
				low = !same && inst.type.is_integer() && inst.type.kind() != TypeKind::I128 &&
					width_bits(inst.type.kind()) == bits;
				break;
			case Opcode::Select:
				passes = same && (k == 1 || k == 2);
				break;
			case Opcode::Return:
				low = k == 0 && inst.type.is_integer() && width_bits(inst.type.kind()) == bits;
				break;
			case Opcode::Unary:
			{
				// (A negation extends its result; a signed complement does not.)
				const lowir::UnaryOp op = static_cast<lowir::UnaryOp>(inst.sub);
				low = same && op == lowir::UnaryOp::Neg;
				passes = same && op == lowir::UnaryOp::BitNot;
				break;
			}
			case Opcode::Call:
				// (A word argument: the callee extends what it reads above it.
				// An indirect callee, the first operand, is no word.)
				low = eh_model_ == EhModel::Host && width_bits(kind) == 32;
				break;
			case Opcode::Binary:
			{
				const lowir::BinaryOp op = static_cast<lowir::BinaryOp>(inst.sub);
				const bool wraps = op == lowir::BinaryOp::Add || op == lowir::BinaryOp::Sub ||
					op == lowir::BinaryOp::Mul || (op == lowir::BinaryOp::Shl && k == 0);
				const bool bitwise = op == lowir::BinaryOp::And || op == lowir::BinaryOp::Or ||
					op == lowir::BinaryOp::Xor;
				const bool no_wrap = (inst.flags & lowir::IF_NO_WRAP) != 0;
				// (A divide by a variable word divides at 32 bits.)
				const bool divides = (op == lowir::BinaryOp::Div || op == lowir::BinaryOp::Mod ||
										 op == lowir::BinaryOp::UDiv || op == lowir::BinaryOp::UMod) &&
					(kind == TypeKind::I32 || kind == TypeKind::U32) && resolve(inst.ops[1]).kind != ValueKind::Integer;
				const bool count = k == 1 &&
					(op == lowir::BinaryOp::Shl || op == lowir::BinaryOp::Shr || op == lowir::BinaryOp::UShr);
				const bool word = same && k < 2 && kind == TypeKind::U32 && bitwise;
				const bool shift = same && k == 0 &&
					(op == lowir::BinaryOp::Shl || op == lowir::BinaryOp::Shr || op == lowir::BinaryOp::UShr) &&
					word_shift(inst);
				low = count || word || shift || (same && k < 2 && ((wraps && !no_wrap) || divides));
				passes = !word && same && k < 2 && (bitwise || (wraps && no_wrap));
				break;
			}
			case Opcode::Store:
				low = k == 0 && inst.type.is_integer() && width_bits(inst.type.kind()) <= bits &&
					!(inst.flags & lowir::IF_VOLATILE);
				break;
			case Opcode::Compare:
				low = k < 2 && same;
				break;
			case Opcode::Branch:
				low = true; // tested at the value's type
				break;
			case Opcode::Convert:
			{
				// (An extension of a narrow source extends its low bits again,
				// where the source would otherwise extend its own.)
				const lowir::ConvertOp op = static_cast<lowir::ConvertOp>(inst.sub);
				// (An unsigned word's wrapping operations extend it for nothing:
				// its extension then stands for it, with no move of its own.)
				const bool extends = (op == lowir::ConvertOp::SExt || op == lowir::ConvertOp::ZExt) &&
					inst.type.is_integer() && inst.type.kind() != TypeKind::I128 &&
					lowir::convert_source_type(inst).kind() == kind && kind != TypeKind::U32 && extended(v.index);
				low = k == 0 && ((truncates_integer(inst) && width_bits(inst.type.kind()) <= bits) || extends);
				break;
			}
			default:
				break;
			}
			if (passes)
				read_as(v, inst.result);
			else if (!low)
				read_in_full(v);
		});
	});
	while (!full.empty())
	{
		const uint32_t reader = full.back();
		full.pop_back();
		for (uint32_t e = first[reader]; e != kNoId; e = passed[e].next)
			read_in_full(Value::temp(passed[e].value));
	}
}

void FunctionSelector::resolve_aliases()
{
	const lowir::FunctionBody& body = *body_;
	// O1+: per temporary, the low bits its value occupies when it is known
	// to be non-negative (64: unknown): zero-extending loads and
	// extensions, compares, and/or/xor/add/mul/shifts by constants of such
	// values, phis of them (inputs laid out earlier). A value that fits its
	// own type's and another's capacity has one canonical register form
	// for both.
	fits_.assign(temps_.size(), 64);
	std::vector<uint8_t> done(level_ >= 1 ? temps_.size() : 0, 0);
	auto bits = [&](Value v) -> unsigned {
		if (v.kind == ValueKind::Integer)
		{
			const Literal& l = literal(v);
			return l.high != 0 || static_cast<int64_t>(l.low) < 0 ? 64u
				: l.low == 0                                      ? 0u
																  : 64u - __builtin_clzll(l.low);
		}
		return v.kind == ValueKind::Temp && v.index < done.size() && done[v.index] ? fits_[v.index] : 64u;
	};
	auto shift_count = [&](Value v) -> int {
		return v.kind == ValueKind::Integer && literal(v).high == 0 && literal(v).low < 64
			? static_cast<int>(literal(v).low)
			: -1;
	};
	auto classify = [&](uint32_t id, uint32_t) {
		const Instruction& inst = body.instructions[id];
		if ((marks_[id] & IM_DEAD) || inst.result == kNoId || !inst.type.is_integer() ||
			inst.type.kind() == TypeKind::I128)
			return;
		const TypeKind kind = inst.type.kind();
		const unsigned width = width_bits(kind);
		unsigned r = 64;
		switch (inst.op)
		{
		case Opcode::Load:
			r = unsigned_narrow(kind) || kind == TypeKind::I1 ? width : 64;
			break;
		case Opcode::Compare:
			r = 1;
			break;
		case Opcode::Unary:
			if (static_cast<lowir::UnaryOp>(inst.sub) == lowir::UnaryOp::CountOnes)
				r = width == 64 ? 7 : 6;
			// A bit scan's index: below 64.
			if (static_cast<lowir::UnaryOp>(inst.sub) == lowir::UnaryOp::CountTrailingZeros ||
				static_cast<lowir::UnaryOp>(inst.sub) == lowir::UnaryOp::CountLeadingZeros)
				r = 6;
			break;
		case Opcode::Copy:
			r = bits(inst.ops[0]);
			break;
		case Opcode::Convert:
		{
			const lowir::ConvertOp op = static_cast<lowir::ConvertOp>(inst.sub);
			const unsigned from = width_bits(lowir::convert_source_type(inst).kind());
			const unsigned b = bits(inst.ops[0]);
			if (from == 0)
				break;
			if (op == lowir::ConvertOp::ZExt)
				r = std::min(b, from);
			else if (op == lowir::ConvertOp::SExt)
				r = b < from ? b : 64;
			else if (op == lowir::ConvertOp::Trunc)
				r = b <= width ? b : 64;
			break;
		}
		case Opcode::Binary:
		{
			const unsigned a = bits(inst.ops[0]), c = bits(inst.ops[1]);
			const int k = shift_count(inst.ops[1]);
			switch (static_cast<lowir::BinaryOp>(inst.sub))
			{
			case lowir::BinaryOp::And:
				r = std::min(a, c);
				break;
			case lowir::BinaryOp::Or:
			case lowir::BinaryOp::Xor:
				r = std::max(a, c);
				break;
			case lowir::BinaryOp::Add:
				r = std::max(a, c) < 63 ? std::max(a, c) + 1 : 64;
				break;
			case lowir::BinaryOp::Mul:
				r = a + c <= 63 ? a + c : 64;
				break;
			case lowir::BinaryOp::Shl:
				r = k >= 0 && a + static_cast<unsigned>(k) <= 63 ? a + static_cast<unsigned>(k) : 64;
				break;
			case lowir::BinaryOp::UShr:
				if (k >= 0)
				{
					const unsigned in = std::min(a, width);
					r = in > static_cast<unsigned>(k) ? in - static_cast<unsigned>(k) : 0;
				}
				break;
			case lowir::BinaryOp::Shr:
				// Arithmetic: below the type's sign bit only.
				if (k >= 0 && a < width)
					r = a > static_cast<unsigned>(k) ? a - static_cast<unsigned>(k) : 0;
				break;
			default:
				break;
			}
			break;
		}
		case Opcode::Phi:
		{
			r = 0;
			for (uint32_t k = 0; k + 1 < inst.extra_count && r < 64; k += 2)
				r = std::max(r, bits(body.operands[inst.extra_first + k + 1]));
			break;
		}
		case Opcode::Select:
			r = std::max(bits(inst.ops[1]), bits(inst.ops[2]));
			break;
		default:
			break;
		}
		// An unsigned narrow value is zero-extended in its register.
		if (unsigned_narrow(kind) && r > width)
			r = width;
		if (r > canonical_bits(kind) && !unsigned_narrow(kind))
			r = 64;
		fits_[inst.result] = static_cast<uint8_t>(r);
		done[inst.result] = 1;
	};
	if (level_ >= 1)
		for_each_inst(classify);
	find_low_reads();
	// Whether one operand reads the temporary, counted the first time it is
	// asked (only a function with the magnitude idiom asks).
	std::vector<uint32_t> reads;
	auto read_once = [&](uint32_t temp) {
		if (reads.empty())
		{
			reads.assign(temps_.size(), 0);
			for_each_inst([&](uint32_t id, uint32_t) {
				const Instruction& inst = body.instructions[id];
				auto count = [&](Value v) {
					if (v.kind == ValueKind::Temp)
						++reads[v.index];
				};
				if (marks_[id] & IM_DEAD)
					return;
				if (inst.op == Opcode::Phi)
					for (uint32_t k = 1; k < inst.extra_count; k += 2)
						count(body.operands[inst.extra_first + k]);
				else
					native::for_each_operand(body, inst, [&](Value v, OperandRole) { count(v); });
			});
			for (uint32_t s = 0; s < slot_state_.size(); ++s)
				if (slot_state_[s] == SS_PROMOTED && slot_value_[s].kind == ValueKind::Temp)
					++reads[slot_value_[s].index];
		}
		return reads[temp] == 1;
	};
	// O1+: the machine's shifts and bit tests take a count's low six bits (or
	// five). A mask of the count that keeps them, or its unsigned remainder
	// by a power of two from 64, read once and only as that count (through
	// at most one integer conversion read once), stands for what it masks:
	// `x >> (n % 64)` shifts by n.
	auto unmask_count = [&](const Instruction& shift) {
		Value c = shift.ops[1];
		for (unsigned step = 0; step < 2; ++step)
		{
			if (c.kind != ValueKind::Temp || c.index < body.parameter_count || body.temps[c.index].def == kNoId)
				return;
			const lowir::InstId def = body.temps[c.index].def;
			const Instruction& d = body.instructions[def];
			if ((marks_[def] & IM_DEAD) || !d.type.is_integer() || d.type.kind() == TypeKind::I128 ||
				d.type.kind() == TypeKind::I1 || !read_once(c.index))
				return;
			const Type from = d.op == Opcode::Convert ? lowir::convert_source_type(d) : d.type;
			if (d.op == Opcode::Convert && step == 0 && from.is_integer() && from.kind() != TypeKind::I128 &&
				from.kind() != TypeKind::I1)
			{
				c = d.ops[0];
				continue;
			}
			if (d.op != Opcode::Binary || (temps_[c.index].flags & TF_ALIAS))
				return;
			const lowir::BinaryOp op = static_cast<lowir::BinaryOp>(d.sub);
			const Value k = resolve(d.ops[1]), masked = resolve(d.ops[0]);
			if (k.kind != ValueKind::Integer || literal(k).high != 0 || masked.kind != ValueKind::Temp)
				return;
			const uint64_t bits = literal(k).low;
			if (!(op == lowir::BinaryOp::And && (bits & 63) == 63) &&
				!(op == lowir::BinaryOp::UMod && bits >= 64 && (bits & (bits - 1)) == 0))
				return;
			alias_[c.index] = masked;
			temps_[c.index].flags |= TF_ALIAS;
			return;
		}
	};
	for_each_inst([&](uint32_t id, uint32_t) {
		const Instruction& inst = body.instructions[id];
		if ((marks_[id] & IM_DEAD) || inst.result == kNoId)
			return;
		if (level_ >= 1 && inst.op == Opcode::Binary && inst.type.is_integer() && inst.type.kind() != TypeKind::I128 &&
			(static_cast<lowir::BinaryOp>(inst.sub) == lowir::BinaryOp::Shl ||
				static_cast<lowir::BinaryOp>(inst.sub) == lowir::BinaryOp::Shr ||
				static_cast<lowir::BinaryOp>(inst.sub) == lowir::BinaryOp::UShr))
			unmask_count(inst);
		const uint32_t r = inst.result;
		Value to = Value::none();
		if (inst.op == Opcode::Const)
		{
			to = inst.ops[0];
			if (to.kind == ValueKind::Integer && inst.type.is_integer() && inst.type.kind() != TypeKind::I128)
			{
				const Literal norm = normalize_literal(inst.type.kind(), literal(to));
				const Literal& old = literal(to);
				if (norm.low != old.low || norm.high != old.high)
					to = add_literal(norm);
			}
		}
		else if (inst.op == Opcode::Copy)
		{
			// The representation of a floating value with its sign cleared, as
			// a floating value of that type: the mask stands for the source,
			// and the copy clears the sign in XMM registers.
			uint32_t masked = kNoId;
			const uint32_t magnitude = level_ >= 1 ? magnitude_source(inst, masked) : kNoId;
			if (magnitude != kNoId && read_once(masked))
			{
				alias_[masked] = Value::temp(magnitude);
				temps_[masked].flags |= TF_ALIAS;
				temps_[r].flags |= TF_MAGNITUDE;
				return;
			}
			const Value src = resolve(inst.ops[0]);
			if (src.kind == ValueKind::Integer && (inst.type.is_integer() || inst.type.is_pointer()) &&
				inst.type.kind() != TypeKind::I128)
			{
				const Literal norm = normalize_literal(inst.type.kind(), literal(src));
				to = (norm.low == literal(src).low && norm.high == literal(src).high) ? src : add_literal(norm);
			}
			else if (src.kind == ValueKind::Float && inst.type.is_float() && level_ < 2)
				to = src;
			else if (src.kind == ValueKind::Temp &&
				(alias_compatible(inst.type, body.temps[src.index].type) ||
					((inst.type.is_integer() && inst.type.kind() != TypeKind::I128) &&
						(known_boolean(src.index) ||
							// (A copy to the other sign no reader reads above
							// its width stands for its source.)
							(low_read(r) && body.temps[src.index].type.is_integer() &&
								width_bits(body.temps[src.index].type.kind()) == width_bits(inst.type.kind())) ||
							fits_[src.index] <= std::min(canonical_bits(inst.type.kind()),
													canonical_bits(body.temps[src.index].type.kind()))))))
				to = src;
		}
		else if (inst.op == Opcode::Load && inst.ops[0].kind == ValueKind::Slot &&
			slot_state_[inst.ops[0].index] == SS_PROMOTED)
		{
			to = resolve(slot_value_[inst.ops[0].index]);
			if (to.kind == ValueKind::Integer && inst.type.is_integer() && inst.type.kind() != TypeKind::I128)
			{
				const Literal norm = normalize_literal(inst.type.kind(), literal(to));
				if (norm.low != literal(to).low || norm.high != literal(to).high)
					to = add_literal(norm);
			}
		}
		else if (inst.op == Opcode::Index)
		{
			// A zero index of a pointer is the pointer; of an object value it
			// is the address of the object's home.
			const Value off = resolve(inst.ops[1]);
			const Value base = resolve(inst.ops[0]);
			if (off.kind == ValueKind::Integer && literal(off).low == 0 && base.kind == ValueKind::Temp &&
				body.temps[base.index].type.is_pointer())
				to = base;
		}
		else if (inst.op == Opcode::Convert)
		{
			// Extensions that keep the normalized register form, and any
			// integer conversion of a materialized Boolean (0 or 1 is
			// normalized at every width).
			const Value src = resolve(inst.ops[0]);
			const TypeKind from = lowir::convert_source_type(inst).kind();
			const TypeKind dest = inst.type.kind();
			const lowir::ConvertOp op = static_cast<lowir::ConvertOp>(inst.sub);
			const bool ints = (inst.type.is_integer() || inst.type.is_pointer()) && dest != TypeKind::I128 &&
				from != TypeKind::I128 &&
				(lowir::convert_source_type(inst).is_integer() || lowir::convert_source_type(inst).is_pointer());
			if (src.kind == ValueKind::Integer && ints)
				to = literal_operation(inst);
			else if (src.kind == ValueKind::Temp && ints)
			{
				// Sign-extending an i1 makes 1 all ones.
				const bool boolean = known_boolean(src.index) &&
					!(op == lowir::ConvertOp::SExt && from == TypeKind::I1);
				const bool extension = (op == lowir::ConvertOp::ZExt &&
										   (from == TypeKind::U8 || from == TypeKind::U16 || from == TypeKind::U32 ||
											   from == TypeKind::I1) &&
										   alias_compatible(inst.type, lowir::convert_source_type(inst))) ||
					(op == lowir::ConvertOp::SExt && signed_narrow(from) &&
						alias_compatible(inst.type, lowir::convert_source_type(inst)));
				// (A source no reader reads above its width keeps no extension,
				// and its fit describes the extended form. An operand read no
				// wider than its width may stand for a source of its other
				// sign, which keeps that sign's extension, not the operand's.)
				const bool other_form = inst.ops[0].kind == ValueKind::Temp && low_read(inst.ops[0].index) &&
					!alias_compatible(lowir::convert_source_type(inst), body.temps[src.index].type);
				const bool canonical = !low_read(src.index) && !other_form;
				// A non-negative value the conversion keeps (O1+): within the
				// bits a zero-extension keeps, below the sign bit a sign
				// extension copies, and a canonical value of the result type.
				const unsigned kept = op == lowir::ConvertOp::ZExt ? width_bits(from)
					: op == lowir::ConvertOp::SExt                 ? width_bits(from) - 1
					: op == lowir::ConvertOp::Trunc                ? 64u
																   : 0u;
				const bool same = fits_[src.index] <= std::min(kept, canonical_bits(dest));
				// A truncation no reader reads above its width stands for its
				// source, whose upper bits they ignore.
				const bool low = truncates_integer(inst) && low_read(r);
				// (A value that fits is already its result's register form.)
				const bool exact = op == lowir::ConvertOp::Trunc && (inst.flags & lowir::IF_EXACT) != 0;
				if (boolean || ((extension || same) && canonical) || low || exact)
					to = src;
			}
		}
		else if (inst.op == Opcode::Unary || inst.op == Opcode::Binary)
			to = literal_operation(inst);
		if (to.kind == ValueKind::None)
			return;
		alias_[r] = to;
		temps_[r].flags |= TF_ALIAS;
	});
}

namespace {

// The largest shift an index moves into its displacement.
const int64_t kShiftLimit = int64_t(1) << 20;

} // namespace

// O1+: a byte offset `x * K` (a multiply, or a shift left) only indexes
// read: K = c * s with s in {2, 4, 8} the addresses' scale and c one lea
// (or a copy and a short shift, which fuse into one) or nothing -- the
// offset holds x * c (an alias of x when c is 1). Every
// reader an index of bytes from a base other than a symbol (whose
// address takes the offset as its index, find_addresses). Likewise an
// offset `x + c` or `x - c` only indexes of 1, 2, 4 or 8 byte elements, or
// such a byte offset that is its alias, read is an alias of x, each address
// taking c in its displacement: the wrapping sum of the address is the same.
// So is a word offset `x + c` or `x - c` that never wraps (`nowrap`): its
// readers read it in full, so x holds its extended form (find_low_reads),
// and that form plus c is the offset's own.
void FunctionSelector::find_scaled_offsets()
{
	const lowir::FunctionBody& body = *body_;
	shift_of_.clear();
	if (level_ < 1)
	{
		scale_of_.clear();
		return;
	}
	scale_of_.assign(temps_.size(), 0);
	// Candidates: the offset temps, with x and the scale (0: a shift).
	std::vector<uint32_t> candidates;
	std::vector<uint8_t> state(temps_.size(), 0); // 1 candidate, 2 disqualified
	std::vector<Value> source(temps_.size());
	std::vector<uint64_t> factor(temps_.size(), 0);
	for_each_inst([&](uint32_t id, uint32_t) {
		const Instruction& inst = body.instructions[id];
		const TypeKind kind = inst.type.kind();
		const bool wide = kind == TypeKind::I64 || kind == TypeKind::Ptr;
		const bool word = (kind == TypeKind::I32 || kind == TypeKind::U32) && (inst.flags & lowir::IF_NO_WRAP) != 0 &&
			!low_read(inst.result);
		if ((marks_[id] & IM_DEAD) || inst.op != Opcode::Binary || inst.result == kNoId ||
			(temps_[inst.result].flags & TF_ALIAS) || (!wide && !word))
			return;
		const lowir::BinaryOp op = static_cast<lowir::BinaryOp>(inst.sub);
		Value x = resolve(inst.ops[0]), k = resolve(inst.ops[1]);
		if ((op == lowir::BinaryOp::Mul || op == lowir::BinaryOp::Add) && x.kind == ValueKind::Integer)
			std::swap(x, k);
		if (x.kind != ValueKind::Temp || k.kind != ValueKind::Integer)
			return;
		if (op == lowir::BinaryOp::Add || op == lowir::BinaryOp::Sub)
		{
			const uint64_t bits = literal(k).low;
			const int64_t c = kind == TypeKind::I32 ? static_cast<int64_t>(static_cast<int32_t>(bits))
				: kind == TypeKind::U32             ? static_cast<int64_t>(static_cast<uint32_t>(bits))
													: static_cast<int64_t>(bits);
			if (c < -kShiftLimit || c > kShiftLimit)
				return;
			state[inst.result] = 1;
			source[inst.result] = x;
			candidates.push_back(inst.result);
			return;
		}
		if (!wide || (op != lowir::BinaryOp::Mul && op != lowir::BinaryOp::Shl) || literal(k).high != 0)
			return;
		const uint64_t K = op == lowir::BinaryOp::Shl ? (literal(k).low < 7 ? uint64_t(1) << literal(k).low : 0)
													  : literal(k).low;
		if (K < 2 || K > 72)
			return;
		uint8_t scale = 0;
		for (uint8_t s = 8; s >= 2 && scale == 0; s = static_cast<uint8_t>(s / 2))
		{
			const uint64_t c = K % s == 0 ? K / s : 0;
			if (c == 1 || c == 2 || c == 3 || c == 4 || c == 5 || c == 8 || c == 9)
				scale = s;
		}
		if (scale == 0)
			return;
		state[inst.result] = 1;
		source[inst.result] = x;
		factor[inst.result] = scale;
		candidates.push_back(inst.result);
	});
	if (candidates.empty())
		return;
	// Every read an index's offset (the operand itself, not an alias).
	for_each_inst([&](uint32_t id, uint32_t) {
		const Instruction& inst = body.instructions[id];
		if ((marks_[id] & IM_DEAD) || (inst.result != kNoId && (temps_[inst.result].flags & TF_ALIAS)))
			return;
		const bool index = inst.op == Opcode::Index && resolve(inst.ops[0]).kind != ValueKind::Symbol;
		const uint32_t bytes = index ? value_bytes(inst.type) : 0;
		auto check = [&](Value v, unsigned position) {
			const Value r = resolve(v);
			if (r.kind != ValueKind::Temp || state[r.index] != 1)
				return;
			const bool width = factor[r.index] != 0 ? bytes == 1 : bytes == 1 || bytes == 2 || bytes == 4 || bytes == 8;
			const bool scaling = factor[r.index] == 0 && inst.op == Opcode::Binary && factor[inst.result] != 0 &&
				source[inst.result] == r;
			if (!scaling && !(width && position == 1 && v.kind == ValueKind::Temp && v.index == r.index))
				state[r.index] = 2;
		};
		if (inst.op == Opcode::Phi)
		{
			for (uint32_t k = 1; k < inst.extra_count; k += 2)
				check(body.operands[inst.extra_first + k], 0);
			return;
		}
		if (inst.op == Opcode::Index)
		{
			check(inst.ops[0], 0);
			check(inst.ops[1], 1);
			return;
		}
		native::for_each_operand(body, inst, [&](Value v, OperandRole) { check(v, 0); });
	});
	auto constant = [&](uint32_t m) {
		const Instruction& def = body.instructions[body.temps[m].def];
		const Value k = resolve(def.ops[1]);
		return k.kind == ValueKind::Integer ? k : resolve(def.ops[0]);
	};
	auto multiplier = [&](uint32_t m) {
		const Value k = constant(m);
		return static_cast<lowir::BinaryOp>(body.instructions[body.temps[m].def].sub) == lowir::BinaryOp::Shl
			? uint64_t(1) << literal(k).low
			: literal(k).low;
	};
	// A shift read by a multiple that holds no alias of it is computed.
	for (uint32_t m : candidates)
		if (factor[m] != 0 && state[source[m].index] == 1 && factor[source[m].index] == 0 &&
			(state[m] != 1 || multiplier(m) != factor[m]))
			state[source[m].index] = 2;
	for (uint32_t m : candidates)
	{
		if (state[m] != 1 || factor[m] != 0)
			continue;
		const int32_t c = static_cast<int32_t>(static_cast<int64_t>(literal(constant(m)).low));
		if (shift_of_.empty())
			shift_of_.assign(temps_.size(), 0);
		shift_of_[m] = static_cast<lowir::BinaryOp>(body.instructions[body.temps[m].def].sub) == lowir::BinaryOp::Sub
			? -c
			: c;
		alias_[m] = source[m];
		temps_[m].flags |= TF_ALIAS;
	}
	for (uint32_t m : candidates)
	{
		if (state[m] != 1 || factor[m] == 0)
			continue;
		scale_of_[m] = static_cast<uint8_t>(factor[m]);
		if (multiplier(m) != factor[m])
			continue;
		alias_[m] = source[m];
		temps_[m].flags |= TF_ALIAS;
		// The byte offset's own shift, in bytes.
		if (!shift_of_.empty() && temps_[source[m].index].flags & TF_ALIAS)
			shift_of_[m] = shift_of_[source[m].index] * static_cast<int32_t>(factor[m]);
	}
}

// ---------------------------------------------------------------------------
// Uses

void FunctionSelector::count_uses()
{
	const lowir::FunctionBody& body = *body_;
	for_each_inst([&](uint32_t id, uint32_t) {
		const Instruction& inst = body.instructions[id];
		if ((marks_[id] & IM_DEAD) || (inst.result != kNoId && (temps_[inst.result].flags & TF_ALIAS)))
			return;
		auto count = [&](Value v) {
			v = resolve(v);
			if (v.kind == ValueKind::Temp)
				++temps_[v.index].uses;
		};
		if (inst.op == Opcode::Phi)
		{
			for (uint32_t k = 1; k < inst.extra_count; k += 2)
				count(body.operands[inst.extra_first + k]);
			return;
		}
		for_each_operand(body, inst, [&](Value v, OperandRole) { count(v); });
	});
}

namespace {

bool is_pure(const Instruction& inst)
{
	switch (inst.op)
	{
	case Opcode::Copy:
	case Opcode::Phi:
	case Opcode::Addr:
	case Opcode::FrameAddress:
	case Opcode::Index:
	case Opcode::Unary:
	case Opcode::Binary:
	case Opcode::Compare:
	case Opcode::Select:
	case Opcode::Convert:
	case Opcode::ExceptionSelector:
	case Opcode::StackAlloc:
		return true;
	// `exception` also takes a catch landing's handler record.
	case Opcode::Exception:
		return false;
	case Opcode::Load:
		return (inst.flags & lowir::IF_VOLATILE) == 0;
	default:
		return false;
	}
}

} // namespace

void FunctionSelector::eliminate_dead()
{
	const lowir::FunctionBody& body = *body_;
	for (uint32_t b = static_cast<uint32_t>(blocks_.size()); b-- > 0;)
	{
		if (!blocks_[b].reachable)
			continue;
		const BlockInfo& block = blocks_[b];
		for (uint32_t k = block.first + block.count; k-- > block.first;)
		{
			const uint32_t i = block_insts_[k];
			const Instruction& inst = body.instructions[i];
			if (!(marks_[i] & IM_DEAD) && inst.result != kNoId && !(temps_[inst.result].flags & TF_ALIAS) &&
				temps_[inst.result].uses == 0 && is_pure(inst))
			{
				marks_[i] |= IM_DEAD;
				temps_[inst.result].flags |= TF_DEAD;
				auto drop = [&](Value v) {
					v = resolve(v);
					if (v.kind == ValueKind::Temp && temps_[v.index].uses > 0)
						--temps_[v.index].uses;
				};
				if (inst.op == Opcode::Phi)
				{
					for (uint32_t k = 1; k < inst.extra_count; k += 2)
						drop(body.operands[inst.extra_first + k]);
				}
				else
					native::for_each_operand(body, inst, [&](Value v, OperandRole) { drop(v); });
			}
		}
	}
}

void FunctionSelector::note_use(Value value, uint32_t inst, uint32_t block, int32_t pos, bool value_use)
{
	value = resolve(value);
	if (value.kind != ValueKind::Temp)
		return;
	TempInfo& t = temps_[value.index];
	++t.uses;
	t.user = inst;
	if (value_use)
		t.flags |= TF_VALUE_USE;
	if (t.block == block && pos >= t.def && !(t.flags & TF_GLOBAL))
	{
		if (pos > t.last)
			t.last = pos;
	}
	else
		t.flags |= TF_GLOBAL;
}

void FunctionSelector::place_uses()
{
	const lowir::FunctionBody& body = *body_;
	const bool entry_loops = !blocks_.empty() && blocks_[0].preds != 0;
	for (uint32_t p = 0; p < body.parameter_count; ++p)
	{
		TempInfo& t = temps_[p];
		t.block = 0;
		t.def = -1;
		t.flags |= TF_PARAM | TF_DEFINED;
		if (entry_loops)
			t.flags |= TF_GLOBAL;
	}
	for_each_inst([&](uint32_t id, uint32_t b) {
		const Instruction& inst = body.instructions[id];
		if (inst.result == kNoId || (marks_[id] & IM_DEAD) || (temps_[inst.result].flags & TF_ALIAS))
			return;
		TempInfo& t = temps_[inst.result];
		t.block = b;
		t.def = inst.op == Opcode::Phi ? -1 : pos_[id];
		t.flags |= TF_DEFINED;
		if (inst.op == Opcode::Phi)
			t.flags |= TF_GLOBAL;
	});
	place_incoming_words();
	for (size_t i = 0; i < temps_.size(); ++i)
	{
		temps_[i].uses = 0;
		temps_[i].user = kNoId;
	}
	for_each_inst([&](uint32_t id, uint32_t b) {
		const Instruction& inst = body.instructions[id];
		if ((marks_[id] & IM_DEAD) || (inst.result != kNoId && (temps_[inst.result].flags & TF_ALIAS)))
			return;
		if (inst.op == Opcode::Phi)
		{
			for (uint32_t k = 0; k + 1 < inst.extra_count; k += 2)
			{
				const uint32_t pred = layout_of_[body.operands[inst.extra_first + k].index];
				if (pred == kNoId || !blocks_[pred].reachable)
					continue;
				note_use(body.operands[inst.extra_first + k + 1], id, pred,
					static_cast<int32_t>(blocks_[pred].count) - 1, true);
			}
			return;
		}
		for_each_operand(
			body, inst, [&](Value v, OperandRole role) { note_use(v, id, b, pos_[id], role == OperandRole::Value); });
	});
	for (size_t i = 0; i < temps_.size(); ++i)
	{
		TempInfo& t = temps_[i];
		const Type type = body.temps[i].type;
		const lowir::InstId def = body.temps[i].def;
		const bool pair = i386_pair(type) &&
			(def == kNoId ||
				(!lowir::is_compare(body.instructions[def].op) &&
					body.instructions[def].op != Opcode::AtomicCompareExchange));
		if (type.is_object() || type.kind() == TypeKind::F80 || type.kind() == TypeKind::I128 || pair)
			t.cls = VClass::Memory;
		else if (type.is_float() || type.is_vector())
			t.cls = VClass::Xmm;
		else if (!type.is_void())
			t.cls = VClass::Gpr;
		if (!(t.flags & TF_DEFINED) && t.uses > 0)
			t.flags |= TF_GLOBAL;
	}
}

// ---------------------------------------------------------------------------
// Addresses and folds

// The elements an index adds beyond its offset's register, in the address's
// displacement (find_scaled_offsets).
int32_t FunctionSelector::index_shift(const Instruction& index) const
{
	const Value raw = index.ops[1];
	return raw.kind == ValueKind::Temp && raw.index < shift_of_.size() ? shift_of_[raw.index] : 0;
}

bool FunctionSelector::address_expr(uint32_t id, AddrExpr& expr) const
{
	const Instruction& inst = body_->instructions[id];
	if (inst.op == Opcode::Addr)
	{
		expr = AddrExpr();
		if (inst.ops[0].kind == ValueKind::Slot)
		{
			expr.kind = AddrExpr::Frame;
			expr.base = inst.ops[0].index;
		}
		else
		{
			expr.kind = AddrExpr::Symbol;
			expr.base = inst.ops[0].index;
		}
		return true;
	}
	if (inst.op != Opcode::Index)
		return false;
	const uint32_t size = value_bytes(inst.type);
	const Value base = resolve(inst.ops[0]);
	expr = AddrExpr();
	switch (base.kind)
	{
	case ValueKind::Slot:
		expr.kind = AddrExpr::Frame;
		expr.base = base.index;
		break;
	case ValueKind::Symbol:
		expr.kind = AddrExpr::Symbol;
		expr.base = base.index;
		break;
	case ValueKind::Temp:
		if (temps_[base.index].cls == VClass::Memory)
		{
			expr.kind = AddrExpr::Home;
			expr.base = base.index;
		}
		else if ((temps_[base.index].flags & TF_LAZY) && temps_[base.index].addr != kNoId)
			expr = addrs_[temps_[base.index].addr];
		else
		{
			expr.kind = AddrExpr::Temp;
			expr.base = base.index;
		}
		break;
	case ValueKind::Integer:
		expr.kind = AddrExpr::Absolute;
		expr.disp = static_cast<int64_t>(literal(base).low);
		break;
	default:
		return false;
	}
	const Value off = resolve(inst.ops[1]);
	if (off.kind == ValueKind::Integer)
	{
		const int64_t k = static_cast<int64_t>(literal(off).low);
		const int64_t limit = int64_t(1) << 30;
		if (k > limit || k < -limit || static_cast<int64_t>(size) * k > limit ||
			static_cast<int64_t>(size) * k < -limit)
			return false;
		expr.disp += k * static_cast<int64_t>(size);
		if (expr.disp > limit || expr.disp < -limit)
			return false;
		return true;
	}
	if (off.kind != ValueKind::Temp)
		return false;
	// The x86 kernel model keeps static data within signed disp32 range.
	// A direct symbol plus an index can use one SIB operand there.
	if (expr.index != kNoId || !(size == 1 || size == 2 || size == 4 || size == 8) ||
		(expr.kind == AddrExpr::Symbol &&
			(!kernel_model_ || !lowir::is_global_kind(program_.symbols[expr.base].kind) ||
				symbol_access(expr.base) != SymbolAccess::Direct)))
		return false;
	// A base and an index both reloaded from homes combine by adding the
	// base from its home (operands.cpp): a register base is full width.
	if (expr.kind == AddrExpr::Temp && register_bytes(body_->temps[expr.base].type.kind()) != 8)
		return false;
	expr.index = off.index;
	expr.scale = static_cast<uint8_t>(size);
	// A scaled byte offset, or one shifted into the displacement
	// (find_scaled_offsets).
	const Value raw = inst.ops[1];
	if (size == 1 && raw.kind == ValueKind::Temp && raw.index < scale_of_.size() && scale_of_[raw.index] != 0)
		expr.scale = scale_of_[raw.index];
	expr.disp += index_shift(inst) * static_cast<int64_t>(size);
	return true;
}

void FunctionSelector::find_addresses()
{
	const lowir::FunctionBody& body = *body_;
	// O1+: the values read as values other than as a call's argument (a
	// frame address read only so rematerializes at each argument).
	std::vector<uint8_t> other_value_use;
	if (level_ >= 1)
	{
		other_value_use.assign(temps_.size(), 0);
		for_each_inst([&](uint32_t id, uint32_t) {
			const Instruction& inst = body.instructions[id];
			if ((marks_[id] & IM_DEAD) || (inst.result != kNoId && (temps_[inst.result].flags & TF_ALIAS)))
				return;
			auto mark = [&](Value v) {
				v = resolve(v);
				if (v.kind == ValueKind::Temp)
					other_value_use[v.index] = 1;
			};
			if (inst.op == Opcode::Phi)
			{
				for (uint32_t k = 1; k < inst.extra_count; k += 2)
					mark(body.operands[inst.extra_first + k]);
				return;
			}
			if (inst.op == Opcode::Call)
			{
				mark(inst.ops[0]);
				return;
			}
			for_each_operand(body, inst, [&](Value v, OperandRole role) {
				if (role == OperandRole::Value)
					mark(v);
			});
		});
	}
	// A base that stops being lazy after an index composed through it (a
	// later index cannot combine with it) leaves that index's expression
	// naming parts nothing reads there: the pass runs again (O1+; -O0
	// keeps its shapes) with such bases never lazy, until none stops.
	std::vector<uint8_t> eager(temps_.size(), 0);
	for (bool again = true; again;)
	{
		again = false;
		addrs_.clear();
		for_each_inst([&](uint32_t id, uint32_t) {
			const Instruction& inst = body.instructions[id];
			if ((inst.op != Opcode::Addr && inst.op != Opcode::Index) || inst.result == kNoId)
				return;
			TempInfo& t = temps_[inst.result];
			t.addr = kNoId;
			if (t.flags & TF_LAZY)
			{
				t.flags &= ~TF_LAZY;
				--stats_.lazy_addresses;
			}
		});
		for_each_inst([&](uint32_t id, uint32_t) {
			const Instruction& inst = body.instructions[id];
			if ((inst.op != Opcode::Addr && inst.op != Opcode::Index) || (marks_[id] & IM_DEAD) ||
				(temps_[inst.result].flags & TF_ALIAS))
				return;
			AddrExpr expr;
			if (!address_expr(id, expr))
			{
				// A lazy base this index cannot combine with (a symbol with a
				// register index, a second index) becomes a register value.
				const Value base = resolve(inst.ops[0]);
				if (inst.op != Opcode::Index || base.kind != ValueKind::Temp || !(temps_[base.index].flags & TF_LAZY))
					return;
				temps_[base.index].flags &= ~TF_LAZY;
				--stats_.lazy_addresses;
				eager[base.index] = 1;
				again = level_ >= 1;
				if (!address_expr(id, expr))
					return;
			}
			TempInfo& t = temps_[inst.result];
			t.addr = static_cast<uint32_t>(addrs_.size());
			addrs_.push_back(expr);
			// A frame or pc-relative symbol address, or a register's plus a
			// displacement, passed to calls (and read through) holds no
			// register: each argument takes it again (emit_call), as a slot
			// argument does; one live across a call would take a callee-saved
			// register, and the reads fold.
			const Instruction* user = t.uses == 1 && t.user != kNoId ? &body.instructions[t.user] : nullptr;
			// A small ignored-result memcpy consumes its pointers as memory
			// operands, before ABI staging, at every level (emit_call).
			const bool copy_address = user != nullptr && user->op == Opcode::Call &&
				unused_fixed_memcpy_bytes(*user) != kNoId &&
				(resolve(body.operands[user->extra_first]) == Value::temp(inst.result) ||
					resolve(body.operands[user->extra_first + 1]) == Value::temp(inst.result));
			const bool remat = (level_ >= 1 || copy_address) &&
				(expr.kind == AddrExpr::Frame || expr.kind == AddrExpr::Temp ||
					(expr.kind == AddrExpr::Symbol && symbol_access(expr.base) == SymbolAccess::Direct)) &&
				expr.index == kNoId && (copy_address || !other_value_use[inst.result]);
			if (((t.flags & TF_VALUE_USE) && !remat) || t.uses == 0)
				return;
			// An address read in other blocks folds there too at O1+ when its
			// register parts are function-level values themselves (their live
			// ranges take the folded uses, register_allocation.cpp).
			const bool registers = expr.kind == AddrExpr::Temp || expr.index != kNoId;
			auto global_part = [&](uint32_t part) {
				return part == kNoId || ((temps_[part].flags & TF_GLOBAL) && temps_[part].cls == VClass::Gpr);
			};
			if ((registers && (t.flags & TF_GLOBAL) &&
					!(level_ >= 1 && global_part(expr.kind == AddrExpr::Temp ? expr.base : kNoId) &&
						global_part(expr.index))) ||
				eager[inst.result])
				return;
			t.flags |= TF_LAZY;
			++stats_.lazy_addresses;
		});
	}
}

// Whether v is an i32 add or subtract that never wraps and is read in full:
// canonical at 64 bits, so a test of its register against zero at that width
// reads its flags. (A value in memory has only its four bytes.)
bool FunctionSelector::canonical_step(Value v) const
{
	if (level_ < 1 || v.kind != ValueKind::Temp || v.index < body_->parameter_count || low_read(v.index) ||
		body_->temps[v.index].def == kNoId)
		return false;
	const Instruction& def = body_->instructions[body_->temps[v.index].def];
	const lowir::BinaryOp op = static_cast<lowir::BinaryOp>(def.sub);
	return def.op == Opcode::Binary && (def.flags & lowir::IF_NO_WRAP) != 0 && def.type.kind() == TypeKind::I32 &&
		(op == lowir::BinaryOp::Add || op == lowir::BinaryOp::Sub);
}

// O1+: an eq/ne compare of a Boolean with 0 or 1 compares the byte (the
// Boolean's setcc may leave bits above it, find_byte_booleans).
TypeKind FunctionSelector::compare_width(const Instruction& compare, const Operand& left) const
{
	const TypeKind kind = compare.type.is_pointer() ? TypeKind::Ptr : compare.type.kind();
	const lowir::ComparePredicate pred = static_cast<lowir::ComparePredicate>(compare.sub);
	if (level_ < 1 || compare.op != Opcode::Compare || !compare.type.is_integer() || kind == TypeKind::I128 ||
		register_bytes(kind) == 1 || (pred != lowir::ComparePredicate::Eq && pred != lowir::ComparePredicate::Ne))
		return kind;
	const Value against = resolve(compare.ops[1]);
	if (kind == TypeKind::I32 && left.kind == OperandKind::Reg && against.kind == ValueKind::Integer &&
		literal(against).high == 0 && literal(against).low == 0 && canonical_step(resolve(compare.ops[0])))
		return TypeKind::I64;
	for (unsigned k = 0; k < 2; ++k)
	{
		const Value v = resolve(compare.ops[k]);
		const Value o = resolve(compare.ops[1 - k]);
		if (v.kind == ValueKind::Temp && known_boolean(v.index) && o.kind == ValueKind::Integer &&
			literal(o).high == 0 && literal(o).low <= 1)
			return TypeKind::U8;
	}
	return kind;
}

// O1+: the materialized Booleans (compares) and one-byte call results
// (the psABI defines their low byte only) whose low byte is all any
// reader reads, so they need no extension (a compare's setcc writes that
// byte, bits 1-7 zero). Reading the byte: a one-byte store of the value, a
// compare at one byte, a compare (eq/ne) of a Boolean with 0 or 1, a
// branch on a Boolean or a one-byte value (both test the byte,
// emit_compare/emit_branch), a one-byte return (the caller extends it)
// and (host objects) a one-byte argument of a call to a function this
// unit defines (which extends a parameter it reads wider on entry). A
// phi, or an and, or or xor, passes its readers' needs to its operands;
// aliases (extensions, truncations of Booleans) pass reads through.
// Grown to a fixed point (uses may precede definitions in layout order).
void FunctionSelector::find_byte_booleans()
{
	const lowir::FunctionBody& body = *body_;
	if (level_ < 1)
		return;
	byte_only_.assign(temps_.size(), 0);
	bool any = false;
	for_each_inst([&](uint32_t id, uint32_t) {
		const Opcode op = body.instructions[id].op;
		any = any || ((op == Opcode::Compare || op == Opcode::Call) && !(marks_[id] & IM_DEAD));
	});
	if (!any)
		return;
	std::vector<uint8_t> wide(temps_.size(), 0);
	auto byte_literal = [&](Value v) {
		v = resolve(v);
		return v.kind == ValueKind::Integer && literal(v).high == 0 && literal(v).low <= 1;
	};
	// To the least fixed point. Only phis, and/or/xor and selects read
	// their operands according to `wide`; every other read marks the same
	// values each round, so rounds after the first revisit those alone.
	bool grown = false;
	// A read of v (by a reader that reads the low byte only when `safe`).
	auto read = [&](Value v, bool safe) {
		if (safe)
			return;
		const auto mark = [&](Value value) {
			const Value r = resolve(value);
			if (r.kind == ValueKind::Temp && !wide[r.index])
			{
				wide[r.index] = 1;
				grown = true;
			}
		};
		// A split boundary consumes its scalar words even when their i128
		// pack is dead. A Boolean within either word must be canonical.
		if (const WordPair* pair = wide_parts(resolve(v)))
		{
			mark(pair->lo);
			mark(pair->hi);
		}
		else
			mark(v);
	};
	auto boolean = [&](Value v) {
		const Value r = resolve(v);
		return r.kind == ValueKind::Temp && known_boolean(r.index);
	};
	std::vector<uint32_t> again;
	bool collecting = true;
	auto visit = [&](uint32_t id) {
		const Instruction& inst = body.instructions[id];
		if ((marks_[id] & IM_DEAD) || (inst.result != kNoId && (temps_[inst.result].flags & TF_ALIAS)))
			return;
		switch (inst.op)
		{
		case Opcode::Phi:
			if (collecting)
				again.push_back(id);
			for (uint32_t k = 1; k < inst.extra_count; k += 2)
				read(body.operands[inst.extra_first + k], !wide[inst.result]);
			return;
		case Opcode::Binary:
		{
			const lowir::BinaryOp op = static_cast<lowir::BinaryOp>(inst.sub);
			if ((op == lowir::BinaryOp::And || op == lowir::BinaryOp::Or || op == lowir::BinaryOp::Xor) &&
				inst.type.is_integer() && inst.type.kind() != TypeKind::I128)
			{
				if (collecting)
					again.push_back(id);
				read(inst.ops[0], !wide[inst.result]);
				read(inst.ops[1], !wide[inst.result]);
				return;
			}
			break;
		}
		case Opcode::Branch:
		case Opcode::Select:
		{
			// A select also passes its readers' needs to its operands.
			const Value r = resolve(inst.ops[0]);
			read(inst.ops[0],
				boolean(inst.ops[0]) ||
					(r.kind == ValueKind::Temp && body.temps[r.index].type.is_integer() &&
						register_bytes(body.temps[r.index].type.kind()) == 1));
			if (inst.op == Opcode::Select)
			{
				if (collecting)
					again.push_back(id);
				read(inst.ops[1], !wide[inst.result]);
				read(inst.ops[2], !wide[inst.result]);
			}
			return;
		}
		case Opcode::Store:
			read(inst.ops[0], register_bytes(inst.type.kind()) == 1);
			read(inst.ops[1], false);
			return;
		case Opcode::Return:
			read(inst.ops[0], inst.type.is_integer() && register_bytes(inst.type.kind()) == 1);
			return;
		case Opcode::Compare:
		{
			const bool byte = inst.type.is_integer() && register_bytes(inst.type.kind()) == 1;
			const lowir::ComparePredicate pred = static_cast<lowir::ComparePredicate>(inst.sub);
			const bool test = pred == lowir::ComparePredicate::Eq || pred == lowir::ComparePredicate::Ne;
			read(inst.ops[0], byte || (test && boolean(inst.ops[0]) && byte_literal(inst.ops[1])));
			read(inst.ops[1], byte || (test && boolean(inst.ops[1]) && byte_literal(inst.ops[0])));
			return;
		}
		case Opcode::Call:
		{
			const Value target = resolve(inst.ops[0]);
			bool own = false;
			if (eh_model_ == EhModel::Host && target.kind == ValueKind::Symbol)
			{
				const lowir::Symbol& s = program_.symbols[target.index];
				own = s.kind == lowir::SymbolKind::FunctionDefinition && s.metadata.binding != ir_model::SBM_WEAK &&
					(s.metadata.flags & lowir::SF_REPLACEABLE) == 0;
			}
			const lowir::Signature* sig = own ? program_.call_boundary(inst) : nullptr;
			const lowir::Parameter* params = sig != nullptr ? program_.parameters_of(*sig) : nullptr;
			read(inst.ops[0], false);
			for (uint32_t k = 0; k < inst.extra_count; ++k)
				read(body.operands[inst.extra_first + k],
					params != nullptr && k < sig->parameter_count && params[k].type.is_integer() &&
						register_bytes(params[k].type.kind()) == 1);
			return;
		}
		default:
			break;
		}
		for_each_operand(body, inst, [&](Value v, OperandRole) { read(v, false); });
	};
	for_each_inst([&](uint32_t id, uint32_t) { visit(id); });
	collecting = false;
	while (grown)
	{
		grown = false;
		for (uint32_t id : again)
			visit(id);
	}
	for_each_inst([&](uint32_t id, uint32_t) {
		const Instruction& inst = body.instructions[id];
		if (inst.result == kNoId || (marks_[id] & IM_DEAD))
			return;
		// (Two Booleans joined are computed in their bytes: emit_binary.)
		if (inst.op == Opcode::Compare ||
			(inst.op == Opcode::Call && inst.type.is_integer() && register_bytes(inst.type.kind()) == 1) ||
			(inst.op == Opcode::Binary && !(temps_[inst.result].flags & TF_ALIAS) && known_boolean(inst.result)))
			byte_only_[inst.result] = !wide[inst.result];
	});
}

namespace {

// The farthest a load folds into its user (find_folds), in instructions.
const int32_t kFoldDistance = 8;

} // namespace

// A load used only by an and can become a memory TEST of its original
// width. A narrow load promoted to the and's type is safe only when the
// mask ignores every promoted bit. Never fold volatile/atomic accesses or
// move a read past anything except aliases and constants.
bool FunctionSelector::fold_mask_load(Value v, Value mask, uint32_t and_id)
{
	if (mask.kind != ValueKind::Integer || v.index < body_->parameter_count || body_->temps[v.index].def == kNoId)
		return false;
	TempInfo& t = temps_[v.index];
	const uint32_t id = body_->temps[v.index].def;
	const Instruction& load = body_->instructions[id];
	if (load.op != Opcode::Load || (load.flags & lowir::IF_VOLATILE) ||
		!(load.type.is_integer() || load.type.is_pointer()) || load.type.kind() == TypeKind::I1 ||
		load.type.kind() == TypeKind::I128 || (t.flags & (TF_GLOBAL | TF_ALIAS | TF_LAZY)) || t.uses != 1 ||
		t.user != and_id || inst_block_[id] != inst_block_[and_id])
		return false;
	const unsigned bits = load.type.is_pointer() ? 64 : lowir::integer_bits(load.type.kind());
	const lowir::Type type = body_->instructions[and_id].type;
	const unsigned tested = type.is_pointer() ? 64 : lowir::integer_bits(type.kind());
	const uint64_t observed = literal(mask).low & (tested == 64 ? ~uint64_t(0) : (uint64_t(1) << tested) - 1);
	if (bits < 64 && observed >= (uint64_t(1) << bits))
		return false;
	if (t.flags & TF_FOLDED)
		return true;
	if (pos_[and_id] <= pos_[id] || pos_[and_id] - pos_[id] > kFoldDistance)
		return false;
	for (uint32_t i = load.next; i != and_id; i = body_->instructions[i].next)
	{
		if (i == kNoId)
			return false;
		const Instruction& between = body_->instructions[i];
		if (!(marks_[i] & IM_DEAD) && between.op != Opcode::Const &&
			(between.result == kNoId || !(temps_[between.result].flags & TF_ALIAS)))
			return false;
	}
	t.flags |= TF_FOLDED;
	++stats_.folded_loads;
	return true;
}

void FunctionSelector::find_folds()
{
	const lowir::FunctionBody& body = *body_;
	// O1+: `x & y` (or `x & (1 << k)`) a branch tests, directly or as a
	// compare with zero fused into it, folds into the branch's test x, y
	// (bt x, k): its register operands live to the branch. The reader takes
	// the value at type `read`, narrower through a truncation that stands for
	// the `and` (resolve_aliases): the test of the whole `and` then serves only
	// when the `and` has no bit above that width.
	auto test_fold = [&](Value x, uint32_t branch_id, Type read) {
		if (level_ < 1 || x.kind != ValueKind::Temp || x.index < body.parameter_count)
			return;
		const Type type = body.temps[x.index].type;
		if (!(type.is_integer() || type.is_pointer()) || type.kind() == TypeKind::I128 || type.kind() == TypeKind::I1)
			return;
		const unsigned read_bits = read.is_pointer() || read.kind() == TypeKind::I128 ? 64 : width_bits(read.kind());
		if (read_bits < (type.is_pointer() ? 64 : width_bits(type.kind())) && fits_[x.index] > read_bits)
			return;
		auto single = [&](Value v, lowir::BinaryOp op) -> const Instruction* {
			if (v.kind != ValueKind::Temp || v.index < body.parameter_count || body.temps[v.index].def == kNoId)
				return nullptr;
			const lowir::InstId def = body.temps[v.index].def;
			const TempInfo& t = temps_[v.index];
			const Instruction& d = body.instructions[def];
			if (d.op != Opcode::Binary || static_cast<lowir::BinaryOp>(d.sub) != op || d.type != type ||
				(t.flags & (TF_GLOBAL | TF_ALIAS | TF_FOLDED | TF_LAZY)) || t.uses != 1 || (marks_[def] & IM_DEAD) ||
				inst_block_[def] != inst_block_[branch_id])
				return nullptr;
			return &d;
		};
		const Instruction* conj = single(x, lowir::BinaryOp::And);
		if (conj == nullptr)
			return;
		// Aliases emit no work. Folding through the and may move a load
		// past these aliases and its comparison, but no effectful operation.
		auto next_work = [&](uint32_t next) {
			while (next != kNoId && next != branch_id)
			{
				const Instruction& step = body.instructions[next];
				if (!(marks_[next] & IM_DEAD) && (step.result == kNoId || !(temps_[step.result].flags & TF_ALIAS)))
					break;
				next = step.next;
			}
			return next;
		};
		const uint32_t next = next_work(conj->next);
		const bool adjacent = next == branch_id ||
			(next != kNoId && body.instructions[next].op == Opcode::Compare &&
				next_work(body.instructions[next].next) == branch_id);
		// `1 << k` read only here, in a type bt tests.
		auto one_bit = [&](Value v) -> const Instruction* {
			const Instruction* bit = type.is_integer() && value_bytes(type) >= 4 ? single(v, lowir::BinaryOp::Shl)
																				 : nullptr;
			const Value one = bit != nullptr ? resolve(bit->ops[0]) : Value::none();
			return one.kind == ValueKind::Integer && literal(one).low == 1 && literal(one).high == 0 ? bit : nullptr;
		};
		for (unsigned k = 0; k < 2; ++k)
		{
			const Value v = resolve(conj->ops[k]);
			if (v.kind != ValueKind::Temp)
				continue;
			// (bt reads the tested value in a register: its load, folded into
			// the `and`, is a load again.)
			if ((temps_[v.index].flags & TF_FOLDED) && body.temps[v.index].def != kNoId &&
				body.instructions[body.temps[v.index].def].op == Opcode::Load &&
				one_bit(resolve(conj->ops[1 - k])) != nullptr)
			{
				temps_[v.index].flags &= static_cast<uint16_t>(~TF_FOLDED);
				--stats_.folded_loads;
				continue;
			}
			const bool folded = (temps_[v.index].flags & TF_FOLDED) != 0;
			if (!adjacent)
			{
				if (folded)
					return;
				continue;
			}
			const bool memory = fold_mask_load(v, resolve(conj->ops[1 - k]), body.temps[x.index].def);
			if (folded && !memory)
				return;
		}
		temps_[x.index].flags |= TF_TESTED;
		const int32_t at = pos_[branch_id];
		auto extend = [&](Value v) {
			v = resolve(v);
			if (v.kind != ValueKind::Temp)
				return;
			TempInfo& c = temps_[v.index];
			if (c.block == inst_block_[branch_id] && !(c.flags & TF_GLOBAL) && c.last < at)
				c.last = at;
			if (c.flags & TF_FOLDED)
			{
				const Instruction& load = body.instructions[body.temps[v.index].def];
				const Value address = resolve(load.ops[0]);
				if (address.kind == ValueKind::Temp)
				{
					TempInfo& a = temps_[address.index];
					if (a.block == inst_block_[branch_id] && a.last < at)
						a.last = at;
				}
			}
		};
		for (unsigned k = 0; k < 2; ++k)
		{
			const Value v = resolve(conj->ops[k]);
			const Instruction* bit = one_bit(v);
			if (bit != nullptr)
			{
				temps_[v.index].flags |= TF_TESTED;
				extend(bit->ops[1]);
				extend(conj->ops[1 - k]);
				return;
			}
		}
		extend(conj->ops[0]);
		extend(conj->ops[1]);
	};

	for_each_inst([&](uint32_t id, uint32_t b) {
		const Instruction& inst = body.instructions[id];
		if ((marks_[id] & IM_DEAD) || inst.result == kNoId)
			return;
		TempInfo& t = temps_[inst.result];
		if ((t.flags & (TF_ALIAS | TF_GLOBAL)) || t.uses != 1 || t.user == kNoId)
			return;
		const uint32_t user_id = t.user;
		if (inst.op == Opcode::AtomicCompareExchange || inst.op == Opcode::AtomicAddFetch)
		{
			fuse_atomic(id);
			return;
		}
		if (sunk_compare(id))
		{
			// Fused into the branch ending the block past other instructions:
			// the operands live until the branch.
			t.flags |= TF_FUSED;
			++stats_.fused_compares;
			for (unsigned k = 0; k < 2; ++k)
			{
				const Value v = inst.ops[k].kind == ValueKind::None ? Value::none() : resolve(inst.ops[k]);
				if (v.kind != ValueKind::Temp)
					continue;
				TempInfo& c = temps_[v.index];
				if (c.block == b && !(c.flags & TF_GLOBAL) && c.last < pos_[user_id])
					c.last = pos_[user_id];
			}
			return;
		}
		// O1+: a compare with zero whose result is a value (no branch or select
		// of its block takes its flags): a tested `and` gives it the condition
		// (test x, y or bt x, k before the set).
		if (level_ >= 1 && inst.op == Opcode::Compare && inst.type.is_integer() && inst.type.kind() != TypeKind::I128)
		{
			const Instruction& reader = body.instructions[user_id];
			const lowir::ComparePredicate pred = static_cast<lowir::ComparePredicate>(inst.sub);
			const Value zero = resolve(inst.ops[1]);
			const bool flags_read = inst_block_[user_id] == b &&
				(reader.op == Opcode::Branch || reader.op == Opcode::Select) &&
				resolve(reader.ops[0]) == Value::temp(inst.result);
			if (!flags_read && (pred == lowir::ComparePredicate::Eq || pred == lowir::ComparePredicate::Ne) &&
				zero.kind == ValueKind::Integer && (literal(zero).low | literal(zero).high) == 0)
			{
				test_fold(resolve(inst.ops[0]), id, inst.type);
				return;
			}
		}
		if (inst_block_[user_id] != b || pos_[user_id] <= pos_[id])
			return;
		// O2+: an `and` only a later select of its block reads as its
		// condition: the select tests it (test x, y before the cmov).
		if (level_ >= 2 && inst.op == Opcode::Binary && static_cast<lowir::BinaryOp>(inst.sub) == lowir::BinaryOp::And)
		{
			const Instruction& user = body.instructions[user_id];
			const Value self = Value::temp(inst.result);
			if (user.op == Opcode::Select && resolve(user.ops[0]) == self && !(resolve(user.ops[1]) == self) &&
				!(resolve(user.ops[2]) == self))
			{
				test_fold(self, user_id, body.temps[user.ops[0].index].type);
				if (t.flags & TF_TESTED)
					return;
			}
		}
		// O1+: a load folds into a later user of its block past a few
		// instructions that write no memory (a hash step's rotation between
		// the field load and the xor reading it); everything else folds
		// into the next instruction only.
		if (pos_[user_id] != pos_[id] + 1)
		{
			if (level_ < 1 || inst.op != Opcode::Load || pos_[user_id] - pos_[id] > kFoldDistance)
				return;
			for (lowir::InstId i = inst.next; i != kNoId && i != user_id; i = body.instructions[i].next)
			{
				const Instruction& between = body.instructions[i];
				if (marks_[i] & IM_DEAD)
					continue;
				const bool quiet = between.op == Opcode::Binary || between.op == Opcode::Unary ||
					between.op == Opcode::Convert || between.op == Opcode::Compare || between.op == Opcode::Copy ||
					between.op == Opcode::Const || between.op == Opcode::Index || between.op == Opcode::Addr ||
					between.op == Opcode::Select ||
					(between.op == Opcode::Load && (between.flags & lowir::IF_VOLATILE) == 0);
				if (!quiet ||
					(between.op == Opcode::Binary &&
						(static_cast<lowir::BinaryOp>(between.sub) == lowir::BinaryOp::Div ||
							static_cast<lowir::BinaryOp>(between.sub) == lowir::BinaryOp::UDiv ||
							static_cast<lowir::BinaryOp>(between.sub) == lowir::BinaryOp::Mod ||
							static_cast<lowir::BinaryOp>(between.sub) == lowir::BinaryOp::UMod)))
					return;
			}
		}
		const Instruction& user = body.instructions[user_id];
		const Value self = Value::temp(inst.result);
		const bool left = resolve(user.ops[0]) == self;
		const bool right = resolve(user.ops[1]) == self;

		// Canonical sign/zero extensions may already be aliases. Fold the
		// original load only when the mask discards every promoted bit.
		if (level_ >= 1 && inst.op == Opcode::Load && user.op == Opcode::Binary &&
			static_cast<lowir::BinaryOp>(user.sub) == lowir::BinaryOp::And && left != right)
		{
			const Value mask = resolve(user.ops[left ? 1 : 0]);
			const lowir::Literal bits = mask.kind == ValueKind::Integer ? literal(mask) : lowir::Literal{};
			const TypeKind kind = user.type.kind();
			const bool normalized = kind == TypeKind::I64 || kind == TypeKind::U32 ||
				(kind == TypeKind::I32 && bits.low < 0xffffffff);
			if (mask.kind == ValueKind::Integer && bits.high == 0 && normalized &&
				(bits.low == 0xff || bits.low == 0xffff || bits.low == 0xffffffff) &&
				fold_mask_load(self, mask, user_id))
			{
				const Value address = resolve(inst.ops[0]);
				if (address.kind == ValueKind::Temp && temps_[address.index].block == b &&
					temps_[address.index].last < pos_[user_id])
					temps_[address.index].last = pos_[user_id];
				return;
			}
		}

		// A mask discards the promoted bits of this single-use extension.
		// Consecutive ordinary load/extension/and: no memory effect moves.
		if (level_ >= 1 && inst.op == Opcode::Convert && user.op == Opcode::Binary &&
			static_cast<lowir::BinaryOp>(user.sub) == lowir::BinaryOp::And && inst.type == user.type &&
			(inst.sub == static_cast<uint8_t>(lowir::ConvertOp::SExt) ||
				inst.sub == static_cast<uint8_t>(lowir::ConvertOp::ZExt)))
		{
			const Value mask = resolve(user.ops[left ? 1 : 0]), value = resolve(inst.ops[0]);
			if (left != right && mask.kind == ValueKind::Integer && value.kind == ValueKind::Temp &&
				value.index >= body.parameter_count && body.temps[value.index].def != kNoId)
			{
				const lowir::Literal bits = literal(mask);
				const unsigned bytes = bits.high == 0 ? (bits.low == 0xff                ? 1
																: bits.low == 0xffff     ? 2
																: bits.low == 0xffffffff ? 4
																						 : 0)
													  : 0;
				const TypeKind kind = user.type.kind();
				const bool normalized = kind == TypeKind::I64 || kind == TypeKind::U32 ||
					(kind == TypeKind::I32 && bytes < 4);
				const lowir::InstId load_id = body.temps[value.index].def;
				const Instruction& load = body.instructions[load_id];
				TempInfo& loaded = temps_[value.index];
				if (bytes != 0 && normalized && load.op == Opcode::Load && load.type.is_integer() &&
					load.type.kind() != TypeKind::I1 && !(load.flags & lowir::IF_VOLATILE) &&
					load.type == lowir::convert_source_type(inst) && register_bytes(load.type.kind()) >= bytes &&
					loaded.uses == 1 && loaded.user == id && !(loaded.flags & (TF_GLOBAL | TF_ALIAS | TF_LAZY)) &&
					inst_block_[load_id] == b && load.next == id && inst.next == user_id)
				{
					t.flags |= TF_FOLDED;
					loaded.flags |= TF_FOLDED;
					++stats_.folded_loads;
					const Value address = resolve(load.ops[0]);
					if (address.kind == ValueKind::Temp && temps_[address.index].block == b &&
						temps_[address.index].last < pos_[user_id])
						temps_[address.index].last = pos_[user_id];
					return;
				}
			}
		}
		const bool logical_not = inst.op == Opcode::Unary &&
			static_cast<lowir::UnaryOp>(inst.sub) == lowir::UnaryOp::Not &&
			(inst.type.is_integer() || inst.type.is_pointer()) && inst.type.kind() != TypeKind::I128;
		// O2+: a compare the next instruction's select reads. A floating
		// equality takes two conditions, which one cmov cannot test.
		const bool one_condition = inst.type.is_integer() || inst.type.is_pointer() ||
			(inst.op == Opcode::Compare && inst.type.is_float() && inst.type.kind() != TypeKind::F80 &&
				static_cast<lowir::ComparePredicate>(inst.sub) != lowir::ComparePredicate::Eq &&
				static_cast<lowir::ComparePredicate>(inst.sub) != lowir::ComparePredicate::Ne);
		if ((inst.op == Opcode::Compare || logical_not) && user.op == Opcode::Select && left &&
			!(resolve(user.ops[1]) == self) && !(resolve(user.ops[2]) == self) && inst.type.kind() != TypeKind::I128 &&
			one_condition)
		{
			t.flags |= TF_FUSED;
			++stats_.fused_compares;
			if (inst.op == Opcode::Compare)
				absorb_count(user, b);
			return;
		}
		if ((inst.op == Opcode::Compare || logical_not) && user.op == Opcode::Branch && left)
		{
			const TypeKind k = inst.type.kind();
			if (k != TypeKind::F80)
			{
				t.flags |= TF_FUSED;
				++stats_.fused_compares;
				const Instruction& cmp = inst;
				const Value zero = cmp.op == Opcode::Compare ? resolve(cmp.ops[1]) : Value::none();
				const lowir::ComparePredicate pred = static_cast<lowir::ComparePredicate>(cmp.sub);
				if (zero.kind == ValueKind::Integer && (literal(zero).low | literal(zero).high) == 0 &&
					(pred == lowir::ComparePredicate::Eq || pred == lowir::ComparePredicate::Ne))
					test_fold(resolve(cmp.ops[0]), user_id, cmp.type);
			}
			return;
		}
		if (inst.op == Opcode::Binary && static_cast<lowir::BinaryOp>(inst.sub) == lowir::BinaryOp::And &&
			user.op == Opcode::Branch && left)
		{
			test_fold(self, user_id, body.temps[user.ops[0].index].type);
			return;
		}
		// A load only the next instruction's branch tests compares in
		// memory (cmp byte [m], 0); O1+: likewise one only a select tests.
		const bool branch_test = (user.op == Opcode::Branch && left) ||
			(level_ >= 1 && user.op == Opcode::Select && left && !(resolve(user.ops[2]) == self));
		// (O1+: a pointer read as an i64 through a retyping copy, the copy
		// an alias, reads the same eight bytes.)
		const bool retyped = level_ >= 1 &&
			((user.type.kind() == TypeKind::I64 && inst.type.is_pointer()) ||
				(user.type.is_pointer() && inst.type.kind() == TypeKind::I64));
		const bool floating = level_ >= 1 && t.cls == VClass::Xmm && user.type == inst.type &&
			(inst.type.kind() == TypeKind::F32 || inst.type.kind() == TypeKind::F64);
		// O1+: a loaded target only an indirect jump reads is jumped through
		// (jmp [m]).
		const bool jump_target = level_ >= 1 && user.op == Opcode::IndirectJump && left && inst.type.is_pointer();
		if (inst.op != Opcode::Load || (inst.flags & lowir::IF_VOLATILE) || (t.cls != VClass::Gpr && !floating) ||
			left == right || (user.type != inst.type && !branch_test && !retyped && !jump_target))
			return;
		const TypeKind k = inst.type.kind();
		bool ok = (branch_test && k != TypeKind::I128 && !floating) || jump_target;
		if (floating)
		{
			// (The operand `ucomis` reads second, where memory is allowed;
			// compare_flags swaps these predicates. The arithmetic loads a
			// first operand into the result's register.)
			const lowir::ComparePredicate pred = static_cast<lowir::ComparePredicate>(user.sub);
			const bool swapped = pred == lowir::ComparePredicate::Lt || pred == lowir::ComparePredicate::Le ||
				pred == lowir::ComparePredicate::Ugt || pred == lowir::ComparePredicate::Uge;
			const lowir::BinaryOp op = static_cast<lowir::BinaryOp>(user.sub);
			if (user.op == Opcode::Compare)
				ok = (swapped ? left : right) && !sunk_compare(user_id);
			else if (user.op == Opcode::Binary)
				ok = op == lowir::BinaryOp::Add || op == lowir::BinaryOp::Mul || op == lowir::BinaryOp::Sub ||
					op == lowir::BinaryOp::Div;
		}
		else if (user.op == Opcode::Compare)
			ok = !sunk_compare(user_id);
		else if (user.op == Opcode::Binary)
		{
			const lowir::BinaryOp op = static_cast<lowir::BinaryOp>(user.sub);
			const bool wide = k == TypeKind::I64 || k == TypeKind::Ptr || k == TypeKind::I32 || k == TypeKind::U32;
			const bool commutative = op == lowir::BinaryOp::Add || op == lowir::BinaryOp::And ||
				op == lowir::BinaryOp::Or || op == lowir::BinaryOp::Xor || op == lowir::BinaryOp::Mul;
			ok = wide && (commutative || (op == lowir::BinaryOp::Sub && right));
		}
		if (!ok)
			return;
		t.flags |= TF_FOLDED;
		++stats_.folded_loads;
		const Value address = resolve(inst.ops[0]);
		if (address.kind == ValueKind::Temp)
		{
			TempInfo& a = temps_[address.index];
			if (a.block == b && a.last < pos_[user_id])
				a.last = pos_[user_id];
		}
	});
}

// O2+: a select between x and x + 1 or x - 1, on a fused compare, takes the
// step from the flags (emit_count). The step, used only there, has no code,
// and the count's chain is one instruction long.
void FunctionSelector::absorb_count(const Instruction& select, uint32_t block)
{
	const TypeKind kind = select.type.kind();
	if (level_ < 2 || (kind != TypeKind::I32 && kind != TypeKind::U32 && kind != TypeKind::I64))
		return;
	const lowir::FunctionBody& body = *body_;
	const uint16_t taken = TF_GLOBAL | TF_ALIAS | TF_DEAD | TF_LAZY | TF_FOLDED | TF_FUSED | TF_TESTED | TF_ROTATED |
		TF_RMW;
	for (unsigned k = 1; k < 3; ++k)
	{
		const Value step = resolve(select.ops[k]);
		const Value base = resolve(select.ops[3 - k]);
		if (step.kind != ValueKind::Temp || base.kind != ValueKind::Temp || body.temps[step.index].def == kNoId)
			continue;
		const uint32_t def = body.temps[step.index].def;
		TempInfo& s = temps_[step.index];
		const Instruction& add = body.instructions[def];
		if (s.uses != 1 || (s.flags & taken) || inst_block_[def] != block || add.op != Opcode::Binary ||
			add.type.kind() != kind || count_step(add, base) == 0)
			continue;
		s.flags |= TF_FUSED;
		return;
	}
}

// O1+: `store (op (load m), x), m`, the load and the operation used once
// each and nothing writing memory between the load and the store, is the
// operation on memory: add, sub, and, or, xor [m], x (x an immediate or a
// register value), or a pointer index by a constant adding its byte
// offset. A narrow store of a wider operation's truncation, its loaded
// operand extended from the store's width, is the narrow operation (the
// low bits depend on the low bits only). The load folds; the extension,
// the operation and the truncation emit nothing; x is read at the store.
// And `(x << k) | (x >> (w - k))` of a 64-bit or u32 x (w its width, 0 < k
// < w; the shifts in either order, or an xor or add, whose operands' bits
// are disjoint too), each shift used once, by the or in its block, is a
// rotation of x: the shifts emit nothing (TF_ROTATED, read at the or) and
// the or rotates x (emit_binary).
void FunctionSelector::find_rmw()
{
	const lowir::FunctionBody& body = *body_;
	rotate_.assign(level_ >= 1 ? temps_.size() : 0, 0);
	if (level_ < 1)
		return;
	const uint16_t taken = TF_GLOBAL | TF_ALIAS | TF_DEAD | TF_LAZY | TF_FUSED | TF_TESTED | TF_ROTATED | TF_RMW;
	// The definition of v, a value of block b used once, free to fold.
	auto single = [&](Value v, uint32_t b, uint16_t also) -> lowir::InstId {
		if (v.kind != ValueKind::Temp || v.index < body.parameter_count)
			return kNoId;
		const lowir::InstId def = body.temps[v.index].def;
		const TempInfo& t = temps_[v.index];
		if (def == kNoId || (marks_[def] & IM_DEAD) || inst_block_[def] != b || t.uses != 1 ||
			(t.flags & (taken | also)) || t.cls != VClass::Gpr)
			return kNoId;
		return def;
	};
	auto convert = [&](const Instruction& inst, lowir::ConvertOp a, lowir::ConvertOp c) {
		const lowir::ConvertOp op = static_cast<lowir::ConvertOp>(inst.sub);
		return inst.op == Opcode::Convert && (op == a || op == c) && inst.type.is_integer() &&
			lowir::convert_source_type(inst).is_integer() && inst.type.kind() != TypeKind::I128 &&
			lowir::convert_source_type(inst).kind() != TypeKind::I128;
	};
	for_each_inst([&](uint32_t id, uint32_t b) {
		const Instruction& store = body.instructions[id];
		if (store.op != Opcode::Store || (marks_[id] & IM_DEAD) || (store.flags & lowir::IF_VOLATILE))
			return;
		const TypeKind kind = store.type.kind();
		if (!(store.type.is_integer() || store.type.is_pointer()) || kind == TypeKind::I128 || kind == TypeKind::I1)
			return;
		const uint32_t bytes = value_bytes(store.type);
		// These updates consume and store the same low bits under either
		// signedness. Boolean arithmetic has only one value bit, so exclude it.
		auto same_width = [&](Type type) {
			return type.kind() == kind ||
				(type.is_integer() && store.type.is_integer() && type.kind() != TypeKind::I1 &&
					value_bytes(type) == bytes);
		};
		const Value v = resolve(store.ops[0]);
		lowir::InstId op_id = single(v, b, TF_FOLDED);
		if (op_id == kNoId)
			return;
		lowir::InstId trunc_id = kNoId;
		if (convert(body.instructions[op_id], lowir::ConvertOp::Trunc, lowir::ConvertOp::Trunc) && bytes < 8 &&
			same_width(body.instructions[op_id].type))
		{
			trunc_id = op_id;
			op_id = single(resolve(body.instructions[trunc_id].ops[0]), b, TF_FOLDED);
			if (op_id == kNoId)
				return;
		}
		const Instruction& op = body.instructions[op_id];
		// A wider integer operation stored narrowly (its truncation elided
		// or not).
		const bool narrow = store.type.is_integer() && op.op == Opcode::Binary && op.type.is_integer() &&
			value_bytes(op.type) > bytes;
		if (!narrow && (trunc_id != kNoId || !same_width(body.temps[op.result].type)))
			return;
		// The load of m, through an extension from the store's width when
		// the store is narrower.
		lowir::InstId ext_id = kNoId;
		auto load_of = [&](Value x) -> lowir::InstId {
			ext_id = kNoId;
			lowir::InstId d = single(x, b, 0);
			if (d != kNoId && narrow && convert(body.instructions[d], lowir::ConvertOp::ZExt, lowir::ConvertOp::SExt))
			{
				if (value_bytes(lowir::convert_source_type(body.instructions[d])) != bytes)
					return kNoId;
				ext_id = d;
				d = single(resolve(body.instructions[d].ops[0]), b, 0);
			}
			if (d == kNoId)
				return kNoId;
			const Instruction& load = body.instructions[d];
			if (load.op != Opcode::Load || (load.flags & lowir::IF_VOLATILE) || !same_width(load.type) ||
				!(resolve(load.ops[0]) == resolve(store.ops[1])))
				return kNoId;
			return d;
		};
		lowir::InstId load_id = kNoId;
		Value other = Value::none();
		if (op.op == Opcode::Binary && !op.type.is_float() && op.type.kind() != TypeKind::I128 &&
			value_bytes(op.type) >= bytes)
		{
			const lowir::BinaryOp bop = static_cast<lowir::BinaryOp>(op.sub);
			if (bop != lowir::BinaryOp::Add && bop != lowir::BinaryOp::Sub && bop != lowir::BinaryOp::And &&
				bop != lowir::BinaryOp::Or && bop != lowir::BinaryOp::Xor)
				return;
			const Value a = resolve(op.ops[0]), c = resolve(op.ops[1]);
			if (a == c)
				return;
			load_id = load_of(a);
			other = c;
			if (load_id == kNoId && bop != lowir::BinaryOp::Sub)
			{
				load_id = load_of(c);
				other = a;
			}
			if (other.kind == ValueKind::Integer)
			{
				if (bytes == 8 && !fits_imm32(imm_for(other, store.type)))
					return;
			}
			else if (other.kind != ValueKind::Temp || (temps_[other.index].flags & (TF_FOLDED | TF_RMW)) ||
				temps_[other.index].cls != VClass::Gpr)
				return;
		}
		else if (op.op == Opcode::Index && kind == TypeKind::Ptr && trunc_id == kNoId)
		{
			const Value c = resolve(op.ops[1]);
			if (c.kind != ValueKind::Integer || literal(c).high != 0 || literal(c).low > 0x7fffffffull ||
				literal(c).low * value_bytes(op.type) > 0x7fffffffull)
				return;
			load_id = load_of(resolve(op.ops[0]));
		}
		if (load_id == kNoId)
			return;
		// Nothing between the load and the store writes memory.
		for (lowir::InstId i = body.instructions[load_id].next; i != id && i != kNoId; i = body.instructions[i].next)
		{
			if (marks_[i] & IM_DEAD)
				continue;
			switch (body.instructions[i].op)
			{
			case Opcode::Binary:
			case Opcode::Unary:
			case Opcode::Convert:
			case Opcode::Compare:
			case Opcode::Select:
			case Opcode::Index:
			case Opcode::Addr:
			case Opcode::Copy:
			case Opcode::Const:
				break;
			case Opcode::Load:
				if (body.instructions[i].flags & lowir::IF_VOLATILE)
					return;
				break;
			default:
				return;
			}
		}
		temps_[body.instructions[load_id].result].flags |= TF_FOLDED;
		temps_[op.result].flags |= TF_RMW;
		if (ext_id != kNoId)
			temps_[body.instructions[ext_id].result].flags |= TF_RMW;
		if (trunc_id != kNoId)
			temps_[body.instructions[trunc_id].result].flags |= TF_RMW;
		++stats_.folded_loads;
		if (other.kind == ValueKind::Temp)
		{
			TempInfo& x = temps_[other.index];
			if (x.block == b && !(x.flags & TF_GLOBAL) && x.last < pos_[id])
				x.last = pos_[id];
		}
	});
	// Variable i64 rotations use x86's modulo-64 counts. Restrict to OR:
	// xor/add overlap when the count is zero, unlike a rotation.
	for_each_inst([&](uint32_t id, uint32_t b) {
		const Instruction& inst = body.instructions[id];
		if ((marks_[id] & IM_DEAD) || inst.op != Opcode::Binary || inst.result == kNoId ||
			static_cast<lowir::BinaryOp>(inst.sub) != lowir::BinaryOp::Or || inst.type.kind() != TypeKind::I64 ||
			(temps_[inst.result].flags & (TF_ALIAS | TF_DEAD)))
			return;
		for (unsigned k = 0; k < 2; ++k)
		{
			const Value l = resolve(inst.ops[k]), r = resolve(inst.ops[1 - k]);
			const lowir::InstId li = single(l, b, TF_FOLDED), ri = single(r, b, TF_FOLDED);
			if (li == kNoId || ri == kNoId)
				continue;
			const Instruction& ls = body.instructions[li];
			const Instruction& rs = body.instructions[ri];
			if (ls.op != Opcode::Binary || rs.op != Opcode::Binary || ls.type != inst.type || rs.type != inst.type ||
				static_cast<lowir::BinaryOp>(ls.sub) != lowir::BinaryOp::Shl ||
				static_cast<lowir::BinaryOp>(rs.sub) != lowir::BinaryOp::UShr ||
				!(resolve(ls.ops[0]) == resolve(rs.ops[0])))
				continue;
			const Value counts[2] = { resolve(ls.ops[1]), resolve(rs.ops[1]) };
			for (unsigned side = 0; side < 2; ++side)
			{
				const lowir::InstId ci = single(counts[side], b, TF_FOLDED);
				if (ci == kNoId || body.instructions[ci].type.kind() != TypeKind::I64)
					continue;
				const Instruction& sub = body.instructions[ci];
				const Value width = resolve(sub.ops[0]);
				if (sub.op != Opcode::Binary || static_cast<lowir::BinaryOp>(sub.sub) != lowir::BinaryOp::Sub ||
					width.kind != ValueKind::Integer || literal(width).high != 0 || literal(width).low != 64 ||
					!(resolve(sub.ops[1]) == counts[1 - side]) || counts[1 - side].kind == ValueKind::Integer)
					continue;
				temps_[l.index].flags |= TF_ROTATED;
				temps_[r.index].flags |= TF_ROTATED;
				temps_[counts[side].index].flags |= TF_ROTATED;
				rotate_[inst.result] = side == 0 ? 254 : 255;
				for (Value v : { resolve(ls.ops[0]), counts[1 - side] })
					if (v.kind == ValueKind::Temp && temps_[v.index].block == b && temps_[v.index].last < pos_[id])
						temps_[v.index].last = pos_[id];
				return;
			}
		}
	});
	// Rotations.
	const uint16_t folded = taken | TF_FOLDED;
	// The count of `x op k` defining v, used once, by `user` in block b, a
	// constant below the width; 0 otherwise.
	auto shift = [&](Value v, uint32_t user, uint32_t b, Type type, lowir::BinaryOp op, Value& x) -> uint64_t {
		if (v.kind != ValueKind::Temp || v.index < body.parameter_count)
			return 0;
		const lowir::InstId def = body.temps[v.index].def;
		const TempInfo& t = temps_[v.index];
		if (def == kNoId || (marks_[def] & IM_DEAD) || inst_block_[def] != b || t.uses != 1 || t.user != user ||
			(t.flags & folded) || t.cls != VClass::Gpr)
			return 0;
		const Instruction& d = body.instructions[def];
		if (d.op != Opcode::Binary || static_cast<lowir::BinaryOp>(d.sub) != op || d.type != type)
			return 0;
		const Value k = resolve(d.ops[1]);
		if (k.kind != ValueKind::Integer || literal(k).high != 0 || literal(k).low >= value_bytes(type) * 8)
			return 0;
		x = resolve(d.ops[0]);
		return literal(k).low;
	};
	for_each_inst([&](uint32_t id, uint32_t b) {
		const Instruction& inst = body.instructions[id];
		if ((marks_[id] & IM_DEAD) || inst.op != Opcode::Binary || inst.result == kNoId ||
			(temps_[inst.result].flags & (TF_ALIAS | TF_DEAD)))
			return;
		const lowir::BinaryOp op = static_cast<lowir::BinaryOp>(inst.sub);
		const TypeKind kind = inst.type.kind();
		if ((op != lowir::BinaryOp::Or && op != lowir::BinaryOp::Xor && op != lowir::BinaryOp::Add) ||
			(kind != TypeKind::I64 && kind != TypeKind::U32))
			return;
		if (rotate_[inst.result] != 0)
			return;
		const uint64_t width = value_bytes(inst.type) * 8;
		for (unsigned k = 0; k < 2; ++k)
		{
			const Value l = resolve(inst.ops[k]);
			const Value r = resolve(inst.ops[1 - k]);
			Value xl, xr;
			const uint64_t left = shift(l, id, b, inst.type, lowir::BinaryOp::Shl, xl);
			const uint64_t right = left != 0 ? shift(r, id, b, inst.type, lowir::BinaryOp::UShr, xr) : 0;
			if (right == 0 || left + right != width || !(xl == xr))
				continue;
			temps_[l.index].flags |= TF_ROTATED;
			temps_[r.index].flags |= TF_ROTATED;
			rotate_[inst.result] = static_cast<uint8_t>(left);
			if (xl.kind == ValueKind::Temp)
			{
				TempInfo& c = temps_[xl.index];
				if (c.block == b && !(c.flags & TF_GLOBAL) && c.last < pos_[id])
					c.last = pos_[id];
			}
			return;
		}
	});
}

// O1+: the high half of the product of two 64-bit values, `trunc i64
// (ushr|shr i128 (mul i128 x, y), 64)`, the shift and the product each used
// once, x and y both zero or both sign extensions of i64 values (or
// literals that are), is one mul (or one-operand imul) leaving it in rdx:
// the product and the shift emit nothing (TF_ROTATED, read at the
// truncation) and the truncation multiplies (emit_high_product). An
// extension the product alone reads emits nothing either; one read
// elsewhere too keeps its i128 home, whose low half the multiply reads.
void FunctionSelector::find_high_products()
{
	const lowir::FunctionBody& body = *body_;
	high_product_.assign(level_ >= 1 ? temps_.size() : 0, 0);
	if (level_ < 1)
		return;
	const uint16_t taken = TF_GLOBAL | TF_ALIAS | TF_DEAD | TF_LAZY | TF_FOLDED | TF_FUSED | TF_TESTED | TF_ROTATED |
		TF_RMW;
	// The definition of v, a value of block b `user` alone reads, `uses` times.
	auto only = [&](Value v, uint32_t user, uint32_t b, uint32_t uses) -> lowir::InstId {
		if (v.kind != ValueKind::Temp || v.index < body.parameter_count)
			return kNoId;
		const lowir::InstId def = body.temps[v.index].def;
		const TempInfo& t = temps_[v.index];
		if (def == kNoId || (marks_[def] & IM_DEAD) || inst_block_[def] != b || t.uses != uses || t.user != user ||
			(t.flags & taken))
			return kNoId;
		return def;
	};
	// The extensions a factor may be: bit 0 zero, bit 1 sign.
	auto kinds = [&](Value v) -> unsigned {
		if (v.kind == ValueKind::Integer)
		{
			const lowir::Literal bits = literal(v);
			const uint64_t sign = (bits.low >> 63) != 0 ? ~0ull : 0;
			return (bits.high == 0 ? 1u : 0u) | (bits.high == sign ? 2u : 0u);
		}
		if (v.kind != ValueKind::Temp || v.index < body.parameter_count || body.temps[v.index].def == kNoId)
			return 0;
		const lowir::InstId def = body.temps[v.index].def;
		const Instruction& e = body.instructions[def];
		if ((marks_[def] & IM_DEAD) || e.op != Opcode::Convert || lowir::convert_source_type(e).kind() != TypeKind::I64)
			return 0;
		const lowir::ConvertOp op = static_cast<lowir::ConvertOp>(e.sub);
		return op == lowir::ConvertOp::ZExt ? 1u : op == lowir::ConvertOp::SExt ? 2u : 0u;
	};
	for_each_inst([&](uint32_t id, uint32_t b) {
		const Instruction& inst = body.instructions[id];
		if ((marks_[id] & IM_DEAD) || inst.op != Opcode::Convert || inst.result == kNoId ||
			static_cast<lowir::ConvertOp>(inst.sub) != lowir::ConvertOp::Trunc || inst.type.kind() != TypeKind::I64 ||
			lowir::convert_source_type(inst).kind() != TypeKind::I128 ||
			(temps_[inst.result].flags & (TF_ALIAS | TF_DEAD)))
			return;
		const Value high = resolve(inst.ops[0]);
		const lowir::InstId shift = only(high, id, b, 1);
		if (shift == kNoId)
			return;
		const Instruction& s = body.instructions[shift];
		const lowir::BinaryOp sop = static_cast<lowir::BinaryOp>(s.sub);
		const Value count = resolve(s.ops[1]);
		if (s.op != Opcode::Binary || (sop != lowir::BinaryOp::UShr && sop != lowir::BinaryOp::Shr) ||
			count.kind != ValueKind::Integer || literal(count).low != 64 || literal(count).high != 0)
			return;
		const Value full = resolve(s.ops[0]);
		const lowir::InstId product = only(full, shift, b, 1);
		if (product == kNoId)
			return;
		const Instruction& m = body.instructions[product];
		if (m.op != Opcode::Binary || static_cast<lowir::BinaryOp>(m.sub) != lowir::BinaryOp::Mul)
			return;
		const Value x = resolve(m.ops[0]), y = resolve(m.ops[1]);
		const unsigned both = kinds(x) & kinds(y);
		if (both == 0 || (x.kind == ValueKind::Integer && y.kind == ValueKind::Integer))
			return;
		temps_[full.index].flags |= TF_ROTATED;
		temps_[high.index].flags |= TF_ROTATED;
		high_product_[inst.result] = static_cast<uint8_t>((both & 1) != 0 ? 1 : 2);
		const bool square = x == y;
		for (const Value v : { x, y })
		{
			if (v.kind != ValueKind::Temp)
				continue;
			const lowir::InstId ext = only(v, product, b, square ? 2 : 1);
			if (ext == kNoId)
				continue;
			temps_[v.index].flags |= TF_ROTATED;
			const Value source = resolve(body.instructions[ext].ops[0]);
			if (source.kind != ValueKind::Temp)
				continue;
			// The source is read at the truncation, after the other factor
			// is loaded into rax: its interval reaches there, so its mask
			// excludes rax and rdx. That includes a source with a frame home
			// (TF_GLOBAL), whose register holds it until its in-block last
			// use (extend_lifetimes).
			TempInfo& c = temps_[source.index];
			if (c.block == b && c.last < pos_[id])
				c.last = pos_[id];
		}
	});
}

// An integer compare or logical not whose only use is a branch or select's
// condition in its block is evaluated there. Its SSA operands stay live;
// fold_load checks intervening effects before moving a memory access.
bool FunctionSelector::sunk_compare(uint32_t id) const
{
	const lowir::FunctionBody& body = *body_;
	const Instruction& inst = body.instructions[id];
	if (inst.result == kNoId || !(inst.type.is_integer() || inst.type.is_pointer()) ||
		inst.type.kind() == TypeKind::I128)
		return false;
	if (inst.op != Opcode::Compare &&
		!(inst.op == Opcode::Unary && static_cast<lowir::UnaryOp>(inst.sub) == lowir::UnaryOp::Not))
		return false;
	const TempInfo& t = temps_[inst.result];
	if ((t.flags & (TF_ALIAS | TF_GLOBAL)) || t.uses != 1 || t.user == kNoId)
		return false;
	const Instruction& user = body.instructions[t.user];
	const Value self = Value::temp(inst.result);
	return (user.op == Opcode::Branch ||
			   (user.op == Opcode::Select && !(resolve(user.ops[1]) == self) && !(resolve(user.ops[2]) == self))) &&
		inst_block_[t.user] == inst_block_[id] && pos_[t.user] > pos_[id] + 1 && resolve(user.ops[0]) == self;
}

// O1+: an atomic operation whose result only the branch ending its block
// tests leaves it in the flags, with no result register: a compare-exchange
// sets the zero flag when it took place (lock cmpxchg; je), an add sets it
// for its sum (lock add; je). The branch reads the result itself, or one
// compare of it with zero (at the sum's own width). Nothing that emits code
// lies between: aliases, and that compare, which the branch fuses.
void FunctionSelector::fuse_atomic(uint32_t id)
{
	const lowir::FunctionBody& body = *body_;
	const Instruction& inst = body.instructions[id];
	TempInfo& t = temps_[inst.result];
	if (level_ < 1 || inst.type.kind() == TypeKind::I128)
		return;
	// The next instruction from `next` on that emits code.
	auto next_work = [&](uint32_t next) {
		while (next != kNoId)
		{
			const Instruction& step = body.instructions[next];
			if (!(marks_[next] & IM_DEAD) && (step.result == kNoId || !(temps_[step.result].flags & TF_ALIAS)))
				break;
			next = step.next;
		}
		return next;
	};
	const uint32_t reader = next_work(inst.next);
	if (reader == kNoId || reader != t.user)
		return;
	const Instruction& user = body.instructions[reader];
	const Value self = Value::temp(inst.result);
	if (user.op == Opcode::Branch)
	{
		if (resolve(user.ops[0]) == self)
			t.flags |= TF_FUSED;
		return;
	}
	const lowir::ComparePredicate pred = static_cast<lowir::ComparePredicate>(user.sub);
	if (user.op != Opcode::Compare || user.result == kNoId ||
		(pred != lowir::ComparePredicate::Eq && pred != lowir::ComparePredicate::Ne) ||
		!(resolve(user.ops[0]) == self) || (inst.op == Opcode::AtomicAddFetch && user.type != inst.type))
		return;
	const Value zero = resolve(user.ops[1]);
	const TempInfo& c = temps_[user.result];
	if (zero.kind != ValueKind::Integer || (literal(zero).low | literal(zero).high) != 0 ||
		(c.flags & (TF_ALIAS | TF_GLOBAL)) || c.uses != 1 || c.user == kNoId || next_work(user.next) != c.user)
		return;
	const Instruction& branch = body.instructions[c.user];
	if (branch.op != Opcode::Branch || !(resolve(branch.ops[0]) == Value::temp(user.result)))
		return;
	t.flags |= TF_TESTED;
	temps_[user.result].flags |= TF_FUSED;
}

// Where an instruction reads its operands: a folded load at its consumer,
// a fused compare at its branch, a tested and/shl at its compare's, a
// rotation's shift at its or.
int32_t FunctionSelector::read_pos(uint32_t id) const
{
	const Instruction& inst = body_->instructions[id];
	if (inst.result != kNoId)
	{
		const TempInfo& t = temps_[inst.result];
		if ((t.flags & (TF_FOLDED | TF_FUSED | TF_TESTED | TF_ROTATED | TF_RMW)) && t.user != kNoId &&
			inst_block_[t.user] == inst_block_[id])
			return read_pos(t.user);
	}
	return pos_[id];
}

// The parts of a lazy address are read wherever it folds: their register
// intervals in the defining block extend to its last use. That includes
// a part with a frame home (TF_GLOBAL), whose register is read until its
// in-block last use: an instruction reading the folded address may write
// one of its fixed registers before reading its operands (a compare's
// immediate scratch), which the part's mask must exclude.
void FunctionSelector::extend_lifetimes()
{
	for (size_t i = temps_.size(); i-- > 0;)
	{
		const TempInfo& t = temps_[i];
		if (!(t.flags & TF_LAZY) || t.addr == kNoId)
			continue;
		const AddrExpr& expr = addrs_[t.addr];
		const uint32_t parts[2] = { expr.kind == AddrExpr::Temp ? expr.base : kNoId, expr.index };
		for (unsigned k = 0; k < 2; ++k)
		{
			if (parts[k] == kNoId)
				continue;
			TempInfo& c = temps_[parts[k]];
			if (c.block == t.block && c.last < t.last)
				c.last = t.last;
		}
	}
}

} // namespace native
