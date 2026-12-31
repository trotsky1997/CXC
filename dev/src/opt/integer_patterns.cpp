#include "opt/integer_patterns.h"
#include <algorithm>
#include "lowir/builder.h"
#include "opt/loops.h"
#include "opt/scalar_fold.h"
namespace opt {
using namespace lowir;
namespace {
uint64_t returned_powers(const FunctionBody& body, Value value, Type type, unsigned& budget)
{
	if (budget == 0 || !type.is_integer() || type.kind() == TypeKind::I128)
		return 0;
	--budget;
	Constant c;
	Literal bits;
	if (literal_constant(body, value, c) && integer_bits(type, c, bits))
		return bits.high == 0 && bits.low != 0 && (bits.low & (bits.low - 1)) == 0 ? bits.low : 0;
	if (!value.is(ValueKind::Temp) || value.index < body.parameter_count || body.temps[value.index].def == kNoId)
		return 0;
	const Instruction& def = body.instructions[body.temps[value.index].def];
	if (def.type != type)
		return 0;
	if (def.op == Opcode::Phi || def.op == Opcode::Select)
	{
		uint64_t out = 0;
		const unsigned count = def.op == Opcode::Phi ? def.extra_count / 2 : 2;
		for (unsigned i = 0; i < count; ++i)
		{
			const Value operand = def.op == Opcode::Phi ? body.operands[def.extra_first + i * 2 + 1] : def.ops[i + 1];
			const uint64_t choice = returned_powers(body, operand, type, budget);
			if (choice == 0)
				return 0;
			out |= choice;
		}
		return out;
	}
	if (def.op == Opcode::Binary && static_cast<BinaryOp>(def.sub) == BinaryOp::Shl &&
		literal_constant(body, def.ops[0], c) && is_integer(type, c, 1))
	{
		const unsigned width = lowir::integer_bits(type.kind());
		return width == 64 ? ~uint64_t(0) : (uint64_t(1) << width) - 1;
	}
	if (def.op == Opcode::Copy)
	{
		const Type from = def.ops[0].is(ValueKind::Temp) ? body.temps[def.ops[0].index].type : type;
		return storage_bytes(from) == storage_bytes(type) ? returned_powers(body, def.ops[0], from, budget) : 0;
	}
	if (def.op == Opcode::Convert)
	{
		const Type from = convert_source_type(def);
		const ConvertOp op = static_cast<ConvertOp>(def.sub);
		uint64_t powers = returned_powers(body, def.ops[0], from, budget);
		const unsigned width = lowir::integer_bits(type.kind()), input = lowir::integer_bits(from.kind());
		if (op == ConvertOp::ZExt)
			return powers;
		if (op == ConvertOp::Trunc)
			return width == 64 || (powers >> width) == 0 ? powers : 0;
		if (op == ConvertOp::SExt)
			return (powers >> (input - 1)) == 0 ? powers : 0;
	}
	return 0;
}

class IntegerPatterns
{
public:
	IntegerPatterns(FunctionBody& body, const std::vector<uint32_t>& uses, IntegerPatternFacts& facts)
		: body_(body), uses_(uses), facts_(facts)
	{}
	bool variable_power_division(BlockId block, InstId& prev, InstId id);
	bool round_power_alignment(BlockId block, InstId& prev, InstId id);
	bool narrow_truncation(Instruction& inst);
	bool unmasked_truncation(Instruction& inst);
	bool repeated_extension(Instruction& inst);
	bool successor_compare(Instruction& inst);
	bool advanced_compare(Instruction& inst);
	bool top_range_compare(Instruction& inst);
	bool offset_equality(Instruction& inst);
	bool field_step(Instruction& inst);

private:
	Value retyped(Value v, unsigned width) const;
	const Instruction* binary(Value v, unsigned width, BinaryOp op, uint64_t& literal) const;
	Value unmasked(Value v, unsigned width, uint64_t kept) const;
	unsigned sign_copies(Value v, Type type, unsigned& budget) const;
	bool power_of_two(Value value, Type type, unsigned& budget, unsigned width = 64);
	Value resolve(Value v) { return facts_.resolve(v); }
	uint64_t possible_bits(Value v, Type t) { return facts_.possible_bits(v, t); }
	bool constant(Value v, Type, Constant& out) { return literal_constant(body_, v, out); }
	const Instruction* producer(Value v) const
	{
		return v.is(ValueKind::Temp) && v.index >= body_.parameter_count && body_.temps[v.index].def != kNoId
			? &body_.instructions[body_.temps[v.index].def]
			: nullptr;
	}
	FunctionBody& body_;
	const std::vector<uint32_t>& uses_;
	IntegerPatternFacts& facts_;
};

// A bounded proof over typed SSA alternatives. Cycles, unknown values and
// zero all fail; no runtime assertion is introduced.
bool IntegerPatterns::power_of_two(Value value, Type type, unsigned& budget, unsigned width)
{
	if (budget == 0)
		return false;
	--budget;
	value = resolve(value);
	width = std::min(width, lowir::integer_bits(type.kind()));
	Constant c;
	Literal bits;
	if (constant(value, type, c) && integer_bits(type, c, bits))
		return width != 0 && bits.high == 0 && bits.low != 0 && (width == 64 || (bits.low >> width) == 0) &&
			(bits.low & (bits.low - 1)) == 0;
	const Instruction* def = producer(value);
	if (def == nullptr || def->type != type)
		return false;
	if (def->op == Opcode::Call && def->ops[0].is(ValueKind::Symbol))
	{
		const uint64_t powers = facts_.returned_power_bits(def->ops[0].index, type);
		return powers != 0 && (width == 64 || (powers >> width) == 0);
	}
	if (def->op == Opcode::Copy)
	{
		const Type from = def->ops[0].is(ValueKind::Temp) ? body_.temps[def->ops[0].index].type : type;
		return from.is_integer() && storage_bytes(from) == storage_bytes(type) &&
			power_of_two(def->ops[0], from, budget, width);
	}
	if (def->op == Opcode::Convert)
	{
		const ConvertOp op = static_cast<ConvertOp>(def->sub);
		const Type from = convert_source_type(*def);
		if (!from.is_integer() || from.kind() == TypeKind::I128 ||
			(op != ConvertOp::ZExt && op != ConvertOp::SExt && op != ConvertOp::Trunc))
			return false;
		if (op == ConvertOp::SExt)
			width = std::min(width, lowir::integer_bits(from.kind()) - 1);
		return power_of_two(def->ops[0], from, budget, width);
	}
	if (def->op == Opcode::Select)
		return power_of_two(def->ops[1], type, budget, width) && power_of_two(def->ops[2], type, budget, width);
	if (def->op == Opcode::Phi && def->extra_count != 0)
	{
		for (uint32_t k = 1; k < def->extra_count; k += 2)
			if (!power_of_two(body_.operands[def->extra_first + k], type, budget, width))
				return false;
		return true;
	}
	if (def->op == Opcode::Binary && static_cast<BinaryOp>(def->sub) == BinaryOp::Shl &&
		constant(def->ops[0], type, c) && is_integer(type, c, 1) &&
		(width == lowir::integer_bits(type.kind()) || possible_bits(def->ops[1], type) < width))
		return true;
	return false;
}

bool IntegerPatterns::variable_power_division(BlockId block, InstId& prev, InstId id)
{
	const Instruction inst = body_.instructions[id];
	if (inst.op != Opcode::Binary || (inst.type.kind() != TypeKind::U32 && inst.type.kind() != TypeKind::I64) ||
		(static_cast<BinaryOp>(inst.sub) != BinaryOp::UDiv && static_cast<BinaryOp>(inst.sub) != BinaryOp::UMod) ||
		resolve(inst.ops[1]).is(ValueKind::Integer))
		return false;
	unsigned budget = 128;
	if (!power_of_two(inst.ops[1], inst.type, budget))
		return false;
	const bool division = static_cast<BinaryOp>(inst.sub) == BinaryOp::UDiv;
	Instruction helper = make_instruction(division ? Opcode::Unary : Opcode::Binary, inst.type);
	helper.sub = static_cast<uint8_t>(
		division ? static_cast<uint8_t>(UnaryOp::CountTrailingZeros) : static_cast<uint8_t>(BinaryOp::Sub));
	helper.ops[0] = inst.ops[1];
	if (!division)
		helper.ops[1] = integer_value(body_, Literal{ 1, 0 });
	helper.location = inst.location;
	const InstId at = append_instruction(body_, helper);
	const TempId temp = append_temp(body_, inst.type, at);
	body_.instructions[at].result = temp;
	insert_after(body_, block, prev, at);
	prev = at;
	Instruction& changed = body_.instructions[id];
	changed.sub = static_cast<uint8_t>(division ? BinaryOp::UShr : BinaryOp::And);
	changed.ops[1] = Value::temp(temp);
	changed.flags = static_cast<decltype(changed.flags)>(changed.flags & ~(IF_EXACT | IF_NO_WRAP));
	return true;
}

// Unsigned ceil division followed by its power-of-two multiple is
// rounding in the type's modular arithmetic, including zero and wraparound.
bool IntegerPatterns::round_power_alignment(BlockId block, InstId& prev, InstId id)
{
	const Instruction inst = body_.instructions[id];
	if (inst.op != Opcode::Binary ||
		(static_cast<BinaryOp>(inst.sub) != BinaryOp::Mul && static_cast<BinaryOp>(inst.sub) != BinaryOp::Shl) ||
		(inst.type.kind() != TypeKind::U32 && inst.type.kind() != TypeKind::I64))
		return false;
	const bool scaled = static_cast<BinaryOp>(inst.sub) == BinaryOp::Shl;
	unsigned scale = 0;
	if (scaled)
	{
		Constant c;
		Literal count;
		if (!constant(inst.ops[1], inst.type, c) || !integer_bits(inst.type, c, count) || count.high != 0 ||
			count.low >= lowir::integer_bits(inst.type.kind()))
			return false;
		scale = static_cast<unsigned>(count.low);
	}
	for (unsigned side = 0; side < (scaled ? 1u : 2u); ++side)
	{
		Value divisor = scaled ? Value::none() : resolve(inst.ops[1 - side]);
		const Instruction* sum = producer(inst.ops[side]);
		if (sum == nullptr || sum->op != Opcode::Binary || sum->type != inst.type ||
			static_cast<BinaryOp>(sum->sub) != BinaryOp::Add || uses_[sum->result] != 1)
			continue;
		for (unsigned arm = 0; arm < 2; ++arm)
		{
			const Value flag = resolve(sum->ops[arm]);
			const Instruction* quotient = producer(sum->ops[1 - arm]);
			if (quotient == nullptr || quotient->op != Opcode::Binary || quotient->type != inst.type ||
				uses_[quotient->result] != 1)
				continue;
			const BinaryOp qop = static_cast<BinaryOp>(quotient->sub);
			bool divided = qop == BinaryOp::UDiv && resolve(quotient->ops[1]) == divisor;
			if (!divided && !scaled && qop == BinaryOp::UDiv)
			{
				Constant a, b;
				divided = constant(quotient->ops[1], inst.type, a) && constant(divisor, inst.type, b) &&
					same_constant(inst.type, a, b);
			}
			if (scaled && (qop == BinaryOp::UDiv || qop == BinaryOp::UShr))
			{
				Constant c;
				Literal bits;
				divided = constant(quotient->ops[1], inst.type, c) && integer_bits(inst.type, c, bits) &&
					bits.high == 0 && bits.low == (qop == BinaryOp::UDiv ? (static_cast<uint64_t>(1) << scale) : scale);
			}
			if (!scaled && qop == BinaryOp::UShr)
			{
				const Instruction* scan = producer(quotient->ops[1]);
				divided = scan != nullptr && scan->op == Opcode::Unary &&
					static_cast<UnaryOp>(scan->sub) == UnaryOp::CountTrailingZeros && resolve(scan->ops[0]) == divisor;
				Constant d, c;
				Literal bits, count;
				if (!divided && constant(divisor, inst.type, d) && integer_bits(inst.type, d, bits) && bits.high == 0 &&
					bits.low != 0 && (bits.low & (bits.low - 1)) == 0 && constant(quotient->ops[1], inst.type, c) &&
					integer_bits(inst.type, c, count))
				{
					unsigned shift = 0;
					while ((static_cast<uint64_t>(1) << shift) != bits.low)
						++shift;
					divided = count.high == 0 && count.low == shift;
				}
			}
			if (!divided)
				continue;
			Value x = resolve(quotient->ops[0]);
			const Instruction* truth = producer(flag);
			for (unsigned depth = 0;
				truth != nullptr && depth < 4 && (truth->op == Opcode::Copy || truth->op == Opcode::Convert); ++depth)
			{
				if (!truth->type.is_integer())
					break;
				if (truth->op == Opcode::Convert)
				{
					const ConvertOp op = static_cast<ConvertOp>(truth->sub);
					if (op != ConvertOp::Trunc && op != ConvertOp::ZExt)
						break;
				}
				truth = producer(truth->ops[0]);
			}
			Constant zero;
			if (truth == nullptr || truth->op != Opcode::Compare || truth->type != inst.type ||
				static_cast<ComparePredicate>(truth->sub) != ComparePredicate::Ne ||
				!constant(truth->ops[1], inst.type, zero) || !is_integer(inst.type, zero, 0))
				continue;
			const Value tested = resolve(truth->ops[0]);
			const Instruction* sub = producer(x);
			if (sub != nullptr && sub->op == Opcode::Binary && sub->type == inst.type &&
				static_cast<BinaryOp>(sub->sub) == BinaryOp::Sub && resolve(sub->ops[1]) == flag &&
				uses_[sub->result] == 1 && resolve(sub->ops[0]) == tested)
			{
				// (x - (x != 0))/d + (x != 0).
				x = tested;
			}
			else
			{
				// x/d + (x%d != 0): for a constant power-of-two divisor,
				// the remainder may also have become x & (d-1).
				// Match the same dividend and exact corresponding literal.
				Constant alignment, operand;
				Literal d, remainder_bits;
				if (scaled)
					d = Literal{ uint64_t(1) << scale, 0 };
				else if (!constant(divisor, inst.type, alignment) || !integer_bits(inst.type, alignment, d))
					continue;
				const Instruction* remainder = producer(tested);
				if (d.high != 0 || d.low == 0 || (d.low & (d.low - 1)) != 0 ||
					remainder == nullptr || remainder->op != Opcode::Binary || remainder->type != inst.type ||
					!(resolve(remainder->ops[0]) == x) ||
					!constant(remainder->ops[1], inst.type, operand) ||
					!integer_bits(inst.type, operand, remainder_bits) || remainder_bits.high != 0)
					continue;
				const BinaryOp rop = static_cast<BinaryOp>(remainder->sub);
				if (!((rop == BinaryOp::UMod && remainder_bits.low == d.low) ||
					(rop == BinaryOp::And && remainder_bits.low == d.low - 1)))
					continue;
			}
			unsigned budget = 128;
			if (!scaled && !power_of_two(divisor, inst.type, budget))
				continue;
			if (scaled)
				divisor = integer_value(body_, Literal{ static_cast<uint64_t>(1) << scale, 0 });
			auto emit = [&](Opcode op, uint8_t sub, Value a, Value b) {
				Instruction helper = make_instruction(op, inst.type);
				helper.sub = sub;
				helper.ops[0] = a;
				helper.ops[1] = b;
				helper.location = inst.location;
				const InstId at = append_instruction(body_, helper);
				const TempId temp = append_temp(body_, inst.type, at);
				body_.instructions[at].result = temp;
				insert_after(body_, block, prev, at);
				prev = at;
				return Value::temp(temp);
			};
			const Value pad = emit(
				Opcode::Binary, static_cast<uint8_t>(BinaryOp::Sub), divisor, integer_value(body_, Literal{ 1, 0 }));
			const Value rounded = emit(Opcode::Binary, static_cast<uint8_t>(BinaryOp::Add), x, pad);
			const Value mask = emit(Opcode::Unary, static_cast<uint8_t>(UnaryOp::Neg), divisor, Value::none());
			Instruction& changed = body_.instructions[id];
			changed.sub = static_cast<uint8_t>(BinaryOp::And);
			changed.ops[0] = rounded;
			changed.ops[1] = mask;
			changed.flags = 0;
			return true;
		}
	}
	return false;
}

// A truncation of arithmetic on extensions of its own type is that arithmetic
// in the narrow type: the low bits of each operation depend only on the low
// bits of its operands.
bool IntegerPatterns::narrow_truncation(Instruction& inst)
{
	if (inst.op != Opcode::Convert || static_cast<ConvertOp>(inst.sub) != ConvertOp::Trunc || !inst.type.is_integer() ||
		inst.type.kind() == TypeKind::I1)
		return false;
	const Instruction* def = producer(inst.ops[0]);
	// (A negation or a complement of one extension likewise.)
	if (def != nullptr && def->op == Opcode::Unary && def->type.is_integer() &&
		(static_cast<UnaryOp>(def->sub) == UnaryOp::Neg || static_cast<UnaryOp>(def->sub) == UnaryOp::BitNot))
	{
		const Instruction* wide = producer(def->ops[0]);
		if (wide == nullptr || wide->op != Opcode::Convert ||
			(static_cast<ConvertOp>(wide->sub) != ConvertOp::SExt &&
				static_cast<ConvertOp>(wide->sub) != ConvertOp::ZExt) ||
			!wide->ops[0].is(ValueKind::Temp) || body_.temps[wide->ops[0].index].type != inst.type)
			return false;
		Instruction rewritten = make_instruction(Opcode::Unary, inst.type);
		rewritten.sub = def->sub;
		rewritten.ops[0] = wide->ops[0];
		rewritten.result = inst.result;
		rewritten.next = inst.next;
		rewritten.location = inst.location;
		inst = rewritten;
		return true;
	}
	if (def == nullptr || def->op != Opcode::Binary || !def->type.is_integer())
		return false;
	const BinaryOp op = static_cast<BinaryOp>(def->sub);
	const bool shift = op == BinaryOp::Shl;
	// (No lanes multiply bytes: the wider form may still run in lanes.)
	const bool product = op == BinaryOp::Mul && storage_bytes(inst.type) > 1;
	if (op != BinaryOp::Add && op != BinaryOp::Sub && op != BinaryOp::And && op != BinaryOp::Or &&
		op != BinaryOp::Xor && !shift && !product)
		return false;
	Value narrow[2] = { Value::none(), Value::none() };
	for (unsigned k = 0; k < 2; ++k)
	{
		const Value v = def->ops[k];
		Constant c;
		Literal bits;
		if (constant(v, def->type, c))
		{
			if (!integer_bits(def->type, c, bits) || (shift && k == 1 && bits.low >= 8 * storage_bytes(inst.type)))
				return false;
			narrow[k] = integer_value(body_, normalize_integer(inst.type, bits));
			continue;
		}
		const Instruction* wide = producer(v);
		if ((shift && k == 1) || wide == nullptr || wide->op != Opcode::Convert ||
			(static_cast<ConvertOp>(wide->sub) != ConvertOp::SExt &&
				static_cast<ConvertOp>(wide->sub) != ConvertOp::ZExt) ||
			!wide->ops[0].is(ValueKind::Temp) || body_.temps[wide->ops[0].index].type != inst.type)
			return false;
		narrow[k] = wide->ops[0];
	}
	if (narrow[0].is(ValueKind::Integer) && narrow[1].is(ValueKind::Integer))
		return false;
	Instruction rewritten = make_instruction(Opcode::Binary, inst.type);
	rewritten.sub = static_cast<uint8_t>(op);
	rewritten.ops[0] = narrow[0];
	rewritten.ops[1] = narrow[1];
	rewritten.result = inst.result;
	rewritten.next = inst.next;
	rewritten.location = inst.location;
	inst = rewritten;
	return true;
}

// Bounded address algebra over typed SSA; no source reconstruction.
class PointerDistance
{
public:
	PointerDistance(FunctionBody& body, IntegerPatternFacts& facts, uint64_t stride)
		: body_(body), facts_(facts), stride_(stride)
	{}
	bool collect(Value& address, bool negative);
	Value emit(BlockId block, InstId& prev, uint32_t location);

private:
	struct Term
	{
		Value value;
		bool negative;
	};
	const Instruction* producer(Value value) const
	{
		return value.is(ValueKind::Temp) && value.index >= body_.parameter_count &&
				body_.temps[value.index].def != kNoId
			? &body_.instructions[body_.temps[value.index].def]
			: nullptr;
	}
	bool record(Value value, uint64_t bytes, bool negative);
	FunctionBody& body_;
	IntegerPatternFacts& facts_;
	uint64_t stride_;
	uint64_t magnitude_ = 0;
	Term terms_[6];
	unsigned count_ = 0;
};

bool PointerDistance::record(Value value, uint64_t bytes, bool negative)
{
	value = facts_.resolve(value);
	const Instruction* def = producer(value);
	if (def != nullptr && def->op == Opcode::Binary && def->type.kind() == TypeKind::I64 &&
		static_cast<BinaryOp>(def->sub) == BinaryOp::Sub && def->ops[0].is(ValueKind::Integer) &&
		body_.literals[def->ops[0].index].low == 0)
	{
		value = facts_.resolve(def->ops[1]);
		negative = !negative;
		def = producer(value);
	}
	else if (def != nullptr && def->op == Opcode::Unary && def->type.kind() == TypeKind::I64 &&
		static_cast<UnaryOp>(def->sub) == UnaryOp::Neg)
	{
		value = facts_.resolve(def->ops[0]);
		negative = !negative;
		def = producer(value);
	}
	if (bytes != stride_ && def != nullptr && def->op == Opcode::Binary && def->type.kind() == TypeKind::I64 &&
		def->ops[1].is(ValueKind::Integer))
	{
		uint64_t scale = body_.literals[def->ops[1].index].low;
		const BinaryOp operation = static_cast<BinaryOp>(def->sub);
		if (operation == BinaryOp::Shl && scale < 63)
			scale = uint64_t(1) << scale;
		else if (operation != BinaryOp::Mul)
			return false;
		if (bytes == 0 || stride_ % bytes != 0 || scale != stride_ / bytes)
			return false;
		value = facts_.resolve(def->ops[0]);
		def = producer(value);
		bytes = stride_;
	}
	if (count_ == 6)
		return false;
	uint64_t bound = 0;
	if (value.is(ValueKind::Integer))
	{
		const int64_t literal = static_cast<int64_t>(body_.literals[value.index].low);
		if (bytes != stride_)
		{
			// Restrict the constant conversion too: neither product nor
			// division may silently wrap while proving an exact quotient.
			const uint64_t absolute = literal < 0 ? uint64_t(0) - uint64_t(literal) : uint64_t(literal);
			if (bytes == 0 || absolute > uint64_t(INT64_MAX) / bytes || (absolute * bytes) % stride_ != 0)
				return false;
			const uint64_t units = absolute * bytes / stride_;
			value = integer_value(body_,
				Literal{ literal < 0 ? uint64_t(0) - units : units, literal < 0 && units != 0 ? ~uint64_t(0) : 0 });
		}
		const uint64_t bits = body_.literals[value.index].low;
		bound = int64_t(bits) < 0 ? uint64_t(0) - bits : bits;
	}
	else
	{
		if (bytes != stride_ || !value.is(ValueKind::Temp) || body_.temps[value.index].type.kind() != TypeKind::I64)
			return false;
		bound = facts_.possible_bits(value, Type::scalar(TypeKind::I64));
		if (bound > uint64_t(INT64_MAX) && def != nullptr && def->op == Opcode::Convert &&
			static_cast<ConvertOp>(def->sub) == ConvertOp::SExt)
		{
			const unsigned width = integer_bits(convert_source_type(*def).kind());
			if (width > 0 && width < 64)
				bound = uint64_t(1) << (width - 1);
		}
	}
	if (stride_ != 1 && (bound > uint64_t(INT64_MAX) / stride_ || magnitude_ > uint64_t(INT64_MAX) / stride_ - bound))
		return false;
	magnitude_ += bound;
	terms_[count_++] = Term{ value, negative };
	return true;
}

bool PointerDistance::collect(Value& address, bool negative)
{
	address = facts_.resolve(address);
	for (unsigned depth = 0; depth < 4; ++depth)
	{
		const Instruction* index = producer(address);
		if (index == nullptr || index->op != Opcode::Index)
			return true;
		// record() may extend only the literal pool, not instructions.
		if (!record(index->ops[1], storage_bytes(index->type), negative))
			return false;
		address = facts_.resolve(index->ops[0]);
	}
	return false;
}

Value PointerDistance::emit(BlockId block, InstId& prev, uint32_t location)
{
	Value value = integer_value(body_, Literal{ 0, 0 });
	for (unsigned i = 0; i < count_; ++i)
	{
		Instruction next = make_instruction(Opcode::Binary, Type::scalar(TypeKind::I64));
		next.sub = static_cast<uint8_t>(terms_[i].negative ? BinaryOp::Sub : BinaryOp::Add);
		next.ops[0] = value;
		next.ops[1] = terms_[i].value;
		next.location = location;
		const InstId id = append_instruction(body_, next);
		body_.instructions[id].result = append_temp(body_, next.type, id);
		insert_after(body_, block, prev, id);
		prev = id;
		value = Value::temp(body_.instructions[id].result);
	}
	return value;
}

// `x + 1 > y` and `x + 1 <= y`, unsigned, of an x that is not its type's
// greatest value (the sum does not wrap), are `x >= y` and `x < y`: a
// vector's `size + 1 > capacity` compares the two words it loaded.
bool IntegerPatterns::successor_compare(Instruction& inst)
{
	if (inst.op != Opcode::Compare || !inst.type.is_integer() || inst.type.kind() == TypeKind::I128)
		return false;
	// The sum on the left: ugt, ule; on the right: ult, uge.
	unsigned side = 0;
	ComparePredicate to = ComparePredicate::Uge;
	switch (static_cast<ComparePredicate>(inst.sub))
	{
	case ComparePredicate::Ugt:
		break;
	case ComparePredicate::Ule:
		to = ComparePredicate::Ult;
		break;
	case ComparePredicate::Ult:
		side = 1;
		to = ComparePredicate::Ule;
		break;
	case ComparePredicate::Uge:
		side = 1;
		to = ComparePredicate::Ugt;
		break;
	default:
		return false;
	}
	const Instruction* sum = producer(inst.ops[side]);
	Constant one;
	if (sum == nullptr || sum->op != Opcode::Binary || static_cast<BinaryOp>(sum->sub) != BinaryOp::Add ||
		sum->type != inst.type || !sum->ops[0].is(ValueKind::Temp) || !constant(sum->ops[1], inst.type, one) ||
		!is_integer(inst.type, one, 1))
		return false;
	const unsigned width = lowir::integer_bits(inst.type.kind());
	const uint64_t all = width >= 64 ? ~static_cast<uint64_t>(0) : (static_cast<uint64_t>(1) << width) - 1;
	if (possible_bits(sum->ops[0], inst.type) == all)
		return false;
	inst.ops[side] = sum->ops[0];
	inst.sub = static_cast<uint8_t>(to);
	return true;
}

// `p + n == p`, of an inbounds `index` (its address calculation does not
// wrap) or of a product that cannot reach the address width, is `n == 0`:
// an empty range's `begin + size != begin` tests the size alone. A
// literal factor of n that cannot wrap its type leaves n's other factor.
bool IntegerPatterns::advanced_compare(Instruction& inst)
{
	const ComparePredicate pred = static_cast<ComparePredicate>(inst.sub);
	if (inst.op != Opcode::Compare || !inst.type.is_pointer() ||
		(pred != ComparePredicate::Eq && pred != ComparePredicate::Ne))
		return false;
	for (unsigned side = 0; side < 2; ++side)
	{
		const Instruction* step = producer(inst.ops[side]);
		if (step == nullptr || step->op != Opcode::Index || !step->ops[1].is(ValueKind::Temp) ||
			!(resolve(step->ops[0]) == resolve(inst.ops[1 - side])) || storage_bytes(step->type) == 0)
			continue;
		Value n = resolve(step->ops[1]);
		Type type = body_.temps[n.index].type;
		if (!type.is_integer() || type.kind() == TypeKind::I128 || type.kind() == TypeKind::I1)
			return false;
		const unsigned width = lowir::integer_bits(type.kind());
		const uint64_t all = width >= 64 ? ~static_cast<uint64_t>(0) : (static_cast<uint64_t>(1) << width) - 1;
		if (step->index_bounds() != IndexBounds::InBounds &&
			(width != 64 || possible_bits(n, type) > all / storage_bytes(step->type)))
			return false;
		for (unsigned depth = 0; depth < 2; ++depth)
		{
			const Instruction* scaled = producer(n);
			Constant c;
			Literal k;
			if (scaled == nullptr || scaled->op != Opcode::Binary || scaled->type != type ||
				!scaled->ops[0].is(ValueKind::Temp) || !constant(scaled->ops[1], type, c) ||
				!integer_bits(type, c, k) || k.high != 0 || k.low == 0)
				break;
			const BinaryOp op = static_cast<BinaryOp>(scaled->sub);
			const uint64_t from = possible_bits(scaled->ops[0], type);
			if (!(op == BinaryOp::Mul && from <= all / k.low) &&
				!(op == BinaryOp::Shl && k.low < width && from <= (all >> k.low)))
				break;
			n = resolve(scaled->ops[0]);
		}
		inst.ops[0] = n;
		inst.ops[1] = integer_value(body_, Literal{ 0, 0 });
		inst.type = type;
		return true;
	}
	return false;
}

// `x - a < n`, unsigned, of a range [a, a + n) that ends at the type's
// greatest value is `x >= a` (and its negation `x < a`): the two markers
// -2 and -1 of a pointer set take one compare of the value itself.
bool IntegerPatterns::top_range_compare(Instruction& inst)
{
	if (inst.op != Opcode::Compare || !inst.type.is_integer() || inst.type.kind() == TypeKind::I128 ||
		inst.type.kind() == TypeKind::I1)
		return false;
	const unsigned width = lowir::integer_bits(inst.type.kind());
	const uint64_t all = width >= 64 ? ~static_cast<uint64_t>(0) : (static_cast<uint64_t>(1) << width) - 1;
	Constant c;
	Literal bits;
	if (!constant(inst.ops[1], inst.type, c) || !integer_bits(inst.type, c, bits))
		return false;
	uint64_t count = bits.low & all;
	bool inside = true;
	switch (static_cast<ComparePredicate>(inst.sub))
	{
	case ComparePredicate::Ult:
		break;
	case ComparePredicate::Uge:
		inside = false;
		break;
	case ComparePredicate::Ugt:
		inside = false;
		[[fallthrough]];
	case ComparePredicate::Ule:
		if (count == all)
			return false;
		++count;
		break;
	default:
		return false;
	}
	const Instruction* moved = producer(inst.ops[0]);
	if (count == 0 || moved == nullptr || moved->op != Opcode::Binary || moved->type != inst.type ||
		!moved->ops[0].is(ValueKind::Temp) || !constant(moved->ops[1], inst.type, c) ||
		!integer_bits(inst.type, c, bits))
		return false;
	const BinaryOp op = static_cast<BinaryOp>(moved->sub);
	if (op != BinaryOp::Sub && op != BinaryOp::Add)
		return false;
	const uint64_t low = (op == BinaryOp::Sub ? bits.low : 0 - bits.low) & all;
	if (((low + count) & all) != 0)
		return false;
	inst.ops[0] = moved->ops[0];
	inst.ops[1] = integer_value(body_, normalize_integer(inst.type, Literal{ low, 0 }));
	inst.sub = static_cast<uint8_t>(inside ? ComparePredicate::Uge : ComparePredicate::Ult);
	return true;
}

// `x + a == k` (and `x - a`, and `!=`) is `x == k - a`, unless the sum is the
// step of the counter x (a phi that reads it); an equality of a
// value retyped at its width (an `int` read as `unsigned`), or truncated
// with no set bit dropped, compares the value as it was. An opcode less its
// first enumerator, compared with a literal, is then the stored byte
// compared in memory (narrow_compare).
bool IntegerPatterns::offset_equality(Instruction& inst)
{
	const ComparePredicate pred = static_cast<ComparePredicate>(inst.sub);
	if (inst.op != Opcode::Compare || !inst.type.is_integer() || inst.type.kind() == TypeKind::I128 ||
		inst.type.kind() == TypeKind::I1 || (pred != ComparePredicate::Eq && pred != ComparePredicate::Ne))
		return false;
	Constant c;
	Literal k, a;
	const Instruction* moved = producer(inst.ops[0]);
	if (moved == nullptr || !moved->ops[0].is(ValueKind::Temp) || !constant(inst.ops[1], inst.type, c) ||
		!integer_bits(inst.type, c, k))
		return false;
	if (moved->op == Opcode::Copy)
	{
		const Type from = body_.temps[moved->ops[0].index].type;
		if (!from.is_integer() || from == inst.type || from.kind() == TypeKind::I1 ||
			lowir::integer_bits(from.kind()) != lowir::integer_bits(inst.type.kind()))
			return false;
		inst.ops[0] = moved->ops[0];
		inst.ops[1] = integer_value(body_, normalize_integer(from, k));
		inst.type = from;
		return true;
	}
	if (moved->op == Opcode::Convert)
	{
		// A truncation that drops no set bit (a flag of a bit-field's word,
		// returned as `bool`): the wide value has the truncated one's bits.
		const Type from = convert_source_type(*moved);
		const unsigned width = lowir::integer_bits(inst.type.kind());
		if (static_cast<ConvertOp>(moved->sub) != ConvertOp::Trunc || !from.is_integer() ||
			from.kind() == TypeKind::I128 || from.kind() == TypeKind::I1 || width >= 64)
			return false;
		const uint64_t all = (static_cast<uint64_t>(1) << width) - 1;
		if ((possible_bits(moved->ops[0], from) & ~all) != 0)
			return false;
		inst.ops[0] = moved->ops[0];
		inst.ops[1] = integer_value(body_, normalize_integer(from, Literal{ k.low & all, 0 }));
		inst.type = from;
		return true;
	}
	const BinaryOp op = static_cast<BinaryOp>(moved->sub);
	if (moved->op != Opcode::Binary || moved->type != inst.type || (op != BinaryOp::Add && op != BinaryOp::Sub) ||
		!constant(moved->ops[1], inst.type, c) || !integer_bits(inst.type, c, a))
		return false;
	// (A counter's step, which its phi reads too, stays the compared value:
	// the counter then steps in place and the step's flags are the test's.)
	const Instruction* counter = uses_[moved->result] > 1 ? producer(moved->ops[0]) : nullptr;
	if (counter != nullptr && counter->op == Opcode::Phi)
		for (uint32_t k = 1; k < counter->extra_count; k += 2)
			if (body_.operands[counter->extra_first + k] == Value::temp(moved->result))
				return false;
	inst.ops[0] = moved->ops[0];
	inst.ops[1] = integer_value(
		body_, normalize_integer(inst.type, Literal{ op == BinaryOp::Sub ? k.low + a.low : k.low - a.low, 0 }));
	return true;
}

// The value a chain of copies at one width retypes.
Value IntegerPatterns::retyped(Value v, unsigned width) const
{
	for (const Instruction* def = producer(v); def != nullptr && def->op == Opcode::Copy; def = producer(v))
	{
		const Value from = def->ops[0];
		if (!def->type.is_integer() || lowir::integer_bits(def->type.kind()) != width || !from.is(ValueKind::Temp) ||
			!body_.temps[from.index].type.is_integer() ||
			lowir::integer_bits(body_.temps[from.index].type.kind()) != width)
			break;
		v = from;
	}
	return v;
}

// The `op` at `width` that makes v from a value and a literal, whose bits
// `literal` receives.
const Instruction* IntegerPatterns::binary(Value v, unsigned width, BinaryOp op, uint64_t& literal) const
{
	const Instruction* def = producer(retyped(v, width));
	Constant c;
	Literal bits;
	if (def == nullptr || def->op != Opcode::Binary || static_cast<BinaryOp>(def->sub) != op ||
		!def->type.is_integer() || lowir::integer_bits(def->type.kind()) != width ||
		!literal_constant(body_, def->ops[1], c) || !integer_bits(def->type, c, bits))
		return nullptr;
	literal = bits.low;
	return def;
}

// v without the masks that keep every one of the `kept` bits.
Value IntegerPatterns::unmasked(Value v, unsigned width, uint64_t kept) const
{
	uint64_t mask = 0;
	for (const Instruction* def = binary(v, width, BinaryOp::And, mask); def != nullptr && (mask & kept) == kept;
		def = binary(v, width, BinaryOp::And, mask))
		v = def->ops[0];
	return v;
}

// A truncation reads only the low bits of its source: a mask that keeps
// every one of them is dropped.
bool IntegerPatterns::unmasked_truncation(Instruction& inst)
{
	if (inst.op != Opcode::Convert || static_cast<ConvertOp>(inst.sub) != ConvertOp::Trunc || !inst.type.is_integer() ||
		inst.type.kind() == TypeKind::I1)
		return false;
	const Type from = convert_source_type(inst);
	if (!from.is_integer() || from.kind() == TypeKind::I128)
		return false;
	const unsigned width = lowir::integer_bits(from.kind()), narrow = lowir::integer_bits(inst.type.kind());
	if (narrow >= width)
		return false;
	const uint64_t kept = (uint64_t(1) << narrow) - 1;
	Value v = inst.ops[0];
	for (;;)
	{
		v = unmasked(v, width, kept);
		// OR and XOR with no set bit in the retained projection also
		// leave the result of the truncation unchanged. Revisit the
		// AND chain after each erased operation to handle mixed chains.
		uint64_t bits = 0;
		const Instruction* neutral = binary(v, width, BinaryOp::Or, bits);
		if (neutral == nullptr)
			neutral = binary(v, width, BinaryOp::Xor, bits);
		if (neutral == nullptr || (bits & kept) != 0)
			break;
		v = neutral->ops[0];
	}
	if (v == inst.ops[0] || !v.is(ValueKind::Temp) || !body_.temps[v.index].type.is_integer() ||
		lowir::integer_bits(body_.temps[v.index].type.kind()) != width)
		return false;
	// (A zero extension of the truncation is the masked value itself.)
	unsigned scanned = 0;
	for (InstId i = inst.next; i != kNoId && scanned < 64; i = body_.instructions[i].next, ++scanned)
	{
		const Instruction& user = body_.instructions[i];
		if (user.op == Opcode::Convert && static_cast<ConvertOp>(user.sub) == ConvertOp::ZExt &&
			user.ops[0] == Value::temp(inst.result))
			return false;
	}
	inst.ops[0] = v;
	inst.flags = 0; // the mask may have made the truncation exact
	set_convert_source_type(inst, body_.temps[v.index].type);
	return true;
}

// The top bits of integer `v` known to equal its sign bit, that bit counted:
// a literal's; the bits an extension adds; the fewest among the values a phi,
// a select or a bitwise operation joins; one otherwise.
unsigned IntegerPatterns::sign_copies(Value v, Type type, unsigned& budget) const
{
	if (budget == 0 || !type.is_integer() || type.kind() == TypeKind::I128 || type.kind() == TypeKind::I1)
		return 1;
	--budget;
	const unsigned width = lowir::integer_bits(type.kind());
	Constant c;
	Literal bits;
	if (literal_constant(body_, v, c))
	{
		if (!integer_bits(type, c, bits))
			return 1;
		const uint64_t sign = (bits.low >> (width - 1)) & 1;
		unsigned copies = 1;
		while (copies < width && ((bits.low >> (width - 1 - copies)) & 1) == sign)
			++copies;
		return copies;
	}
	const Instruction* def = producer(v);
	if (def == nullptr || !def->type.is_integer() || lowir::integer_bits(def->type.kind()) != width)
		return 1;
	if (def->op == Opcode::Copy)
	{
		const Type from = def->ops[0].is(ValueKind::Temp) ? body_.temps[def->ops[0].index].type : def->type;
		return from.is_integer() && lowir::integer_bits(from.kind()) == width ? sign_copies(def->ops[0], from, budget)
																			  : 1;
	}
	if (def->op == Opcode::Convert)
	{
		const ConvertOp op = static_cast<ConvertOp>(def->sub);
		const Type from = convert_source_type(*def);
		if (!from.is_integer() || lowir::integer_bits(from.kind()) >= width)
			return 1;
		const unsigned added = width - lowir::integer_bits(from.kind());
		return op == ConvertOp::SExt ? added + sign_copies(def->ops[0], from, budget)
			: op == ConvertOp::ZExt  ? added
									 : 1;
	}
	// An in-range arithmetic right shift replicates the input sign bit
	// and moves its existing sign copies toward the retained low bits.
	// Logical and variable/out-of-range shifts give no such fact here.
	if (def->op == Opcode::Binary && static_cast<BinaryOp>(def->sub) == BinaryOp::Shr &&
		literal_constant(body_, def->ops[1], c) && integer_bits(def->type, c, bits) &&
		bits.high == 0 && bits.low < width)
		return std::min(width, static_cast<unsigned>(bits.low) + sign_copies(def->ops[0], def->type, budget));
	const bool bitwise = def->op == Opcode::Binary &&
		(static_cast<BinaryOp>(def->sub) == BinaryOp::And || static_cast<BinaryOp>(def->sub) == BinaryOp::Or ||
			static_cast<BinaryOp>(def->sub) == BinaryOp::Xor);
	if (def->op != Opcode::Phi && def->op != Opcode::Select && !bitwise)
		return 1;
	unsigned least = width;
	const unsigned count = def->op == Opcode::Phi ? def->extra_count / 2 : 2;
	for (unsigned i = 0; i < count && least > 1; ++i)
	{
		const Value in = def->op == Opcode::Phi ? body_.operands[def->extra_first + i * 2 + 1]
												: def->ops[def->op == Opcode::Select ? i + 1 : i];
		if (!(in.is(ValueKind::Temp) && in.index == def->result))
			least = std::min(least, sign_copies(in, def->type, budget));
	}
	return least;
}

// A sign extension of a truncation of a value of the extension's width that
// already repeats the kept sign bit above it: the value itself.
bool IntegerPatterns::repeated_extension(Instruction& inst)
{
	if (inst.op != Opcode::Convert || static_cast<ConvertOp>(inst.sub) != ConvertOp::SExt || !inst.type.is_integer() ||
		inst.type.kind() == TypeKind::I128)
		return false;
	const Type from = convert_source_type(inst);
	const Instruction* cut = producer(inst.ops[0]);
	if (!from.is_integer() || from.kind() == TypeKind::I1 || cut == nullptr || cut->op != Opcode::Convert ||
		static_cast<ConvertOp>(cut->sub) != ConvertOp::Trunc || !cut->ops[0].is(ValueKind::Temp))
		return false;
	const Type wide = body_.temps[cut->ops[0].index].type;
	const unsigned width = lowir::integer_bits(inst.type.kind()), narrow = lowir::integer_bits(from.kind());
	unsigned budget = 16;
	if (!wide.is_integer() || lowir::integer_bits(wide.kind()) != width || narrow >= width ||
		lowir::integer_bits(cut->type.kind()) != narrow || sign_copies(cut->ops[0], wide, budget) < width - narrow + 1)
		return false;
	inst.op = Opcode::Copy;
	inst.sub = 0;
	inst.flags = 0;
	inst.immediate = 0;
	inst.ops[0] = cut->ops[0];
	return true;
}

// A bit-field at the top of its storage unit, stepped and written back:
// `((x >> k) + c) << k | (x & low k bits)` is `x + (c << k)`. The step's
// carries leave at the unit's top as they leave the field's, and the sum
// keeps the bits under the field.
bool IntegerPatterns::field_step(Instruction& inst)
{
	if (inst.op != Opcode::Binary || static_cast<BinaryOp>(inst.sub) != BinaryOp::Or || !inst.type.is_integer() ||
		inst.type.kind() == TypeKind::I128 || inst.type.kind() == TypeKind::I1)
		return false;
	const unsigned width = lowir::integer_bits(inst.type.kind());
	const uint64_t all = width >= 64 ? ~uint64_t(0) : (uint64_t(1) << width) - 1;
	for (unsigned k = 0; k < 2; ++k)
	{
		uint64_t count = 0, step = 0, read = 0, mask = 0;
		const Instruction* placed = binary(inst.ops[k], width, BinaryOp::Shl, count);
		if (placed == nullptr || count == 0 || count >= width)
			continue;
		// Under the shift only the field's own bits of each value count.
		const uint64_t kept = all >> count, low = (uint64_t(1) << count) - 1;
		const Value sum = unmasked(placed->ops[0], width, kept);
		const Instruction* stepped = binary(sum, width, BinaryOp::Add, step);
		const bool down = stepped == nullptr;
		if (down && (stepped = binary(sum, width, BinaryOp::Sub, step)) == nullptr)
			continue;
		const Value field = unmasked(stepped->ops[0], width, kept);
		const Instruction* shift = binary(field, width, BinaryOp::UShr, read);
		if (shift == nullptr && (shift = binary(field, width, BinaryOp::Shr, read)) == nullptr)
			continue;
		const Instruction* rest = binary(inst.ops[1 - k], width, BinaryOp::And, mask);
		if (read != count || rest == nullptr || (mask & all) != low ||
			!(retyped(rest->ops[0], width) == retyped(shift->ops[0], width)))
			continue;
		const Value unit = retyped(rest->ops[0], width);
		Value from = Value::none();
		for (const Value v : { rest->ops[0], shift->ops[0], unit })
			if (v.is(ValueKind::Temp) && body_.temps[v.index].type == inst.type)
				from = v;
		if (from.is(ValueKind::None))
			continue;
		inst.sub = static_cast<uint8_t>(BinaryOp::Add);
		inst.flags = 0;
		inst.ops[0] = from;
		inst.ops[1] = integer_value(
			body_, normalize_integer(inst.type, Literal{ ((down ? 0 - step : step) << count) & all, 0 }));
		return true;
	}
	return false;
}

} // namespace

bool simplify_integer_compare(
	FunctionBody& body, const std::vector<uint32_t>& uses, IntegerPatternFacts& facts, Instruction& instruction)
{
	IntegerPatterns patterns(body, uses, facts);
	return patterns.successor_compare(instruction) || patterns.advanced_compare(instruction) ||
		patterns.top_range_compare(instruction) || patterns.offset_equality(instruction);
}

// An exact quotient (`div exact`, `udiv exact`, `shr exact`, `ushr exact`
// by a literal: no set bit or remainder lost) is zero exactly when its
// dividend is, and two by one divisor are equal exactly when their
// dividends are: equality compares the dividends (a vector's `size() != 0`
// tests its end against its begin, not their scaled distance).
bool simplify_exact_compare(FunctionBody& body, Instruction& inst)
{
	if (!inst.type.is_integer() || inst.type.kind() == TypeKind::I128)
		return false;
	const ComparePredicate pred = static_cast<ComparePredicate>(inst.sub);
	if (pred != ComparePredicate::Eq && pred != ComparePredicate::Ne)
		return false;
	auto quotient = [&](Value v) -> const Instruction* {
		if (!v.is(ValueKind::Temp) || v.index < body.parameter_count || body.temps[v.index].def == kNoId)
			return nullptr;
		const Instruction* q = &body.instructions[body.temps[v.index].def];
		if (q->op != Opcode::Binary || (q->flags & IF_EXACT) == 0 || q->type != inst.type ||
			!q->ops[0].is(ValueKind::Temp) || !q->ops[1].is(ValueKind::Integer))
			return nullptr;
		const BinaryOp op = static_cast<BinaryOp>(q->sub);
		if (op != BinaryOp::Div && op != BinaryOp::UDiv && op != BinaryOp::Shr && op != BinaryOp::UShr)
			return nullptr;
		const Literal k = body.literals[q->ops[1].index];
		return k.low != 0 || k.high != 0 ? q : nullptr;
	};
	// The dividend's type: the quotient's, or a pointer (a pointer
	// difference's operands) compared as a pointer.
	auto dividend_type = [&](const Instruction& q, Type& out) {
		const Type t = body.temps[q.ops[0].index].type;
		if (t == inst.type || (t.is_pointer() && storage_bytes(inst.type) == 8))
		{
			out = t;
			return true;
		}
		return false;
	};
	const Instruction* a = quotient(inst.ops[0]);
	Type type;
	if (a != nullptr && inst.ops[1].is(ValueKind::Integer))
	{
		const Literal zero = normalize_integer(inst.type, body.literals[inst.ops[1].index]);
		if (zero.low != 0 || zero.high != 0 || !dividend_type(*a, type))
			return false;
		inst.ops[0] = a->ops[0];
		inst.ops[1] = integer_value(body, Literal{ 0, 0 });
		inst.type = type;
		return true;
	}
	const Instruction* b = quotient(inst.ops[1]);
	Type other;
	if (a == nullptr || b == nullptr || a->sub != b->sub ||
		!(a->ops[1] == b->ops[1] ||
			(body.literals[a->ops[1].index].low == body.literals[b->ops[1].index].low &&
				body.literals[a->ops[1].index].high == body.literals[b->ops[1].index].high)) ||
		!dividend_type(*a, type) || !dividend_type(*b, other) || type != other)
		return false;
	inst.ops[0] = a->ops[0];
	inst.ops[1] = b->ops[0];
	inst.type = type;
	return true;
}

bool simplify_integer_conversion(
	FunctionBody& body, const std::vector<uint32_t>& uses, IntegerPatternFacts& facts, Instruction& instruction)
{
	IntegerPatterns patterns(body, uses, facts);
	return patterns.narrow_truncation(instruction) || patterns.unmasked_truncation(instruction) ||
		patterns.repeated_extension(instruction);
}

bool simplify_field_step(
	FunctionBody& body, const std::vector<uint32_t>& uses, IntegerPatternFacts& facts, Instruction& instruction)
{
	IntegerPatterns patterns(body, uses, facts);
	return patterns.field_step(instruction);
}

bool tested_not_negative(const FunctionContext& context, BlockId block, Value v)
{
	// The most dominators read for one value.
	constexpr unsigned kTestedDominators = 8;
	const FunctionBody& body = context.body;
	const Cfg& cfg = context.cfg;
	if (!v.is(ValueKind::Temp) || block >= cfg.idom.size())
		return false;
	const Type type = body.temps[v.index].type;
	if (!type.is_integer() || type.kind() == TypeKind::I1 || type.kind() == TypeKind::I128)
		return false;
	const unsigned spare = 64 - lowir::integer_bits(type.kind());
	const auto signed_literal = [&](Value k, int64_t& out) {
		if (!k.is(ValueKind::Integer))
			return false;
		out = static_cast<int64_t>(body.literals[k.index].low << spare) >> spare;
		return true;
	};
	// The value v is one less than.
	Value above = Value::none();
	if (v.index >= body.parameter_count && body.temps[v.index].def != kNoId)
	{
		const Instruction& def = body.instructions[body.temps[v.index].def];
		int64_t step;
		if (def.op == Opcode::Binary && def.type == type && signed_literal(def.ops[1], step) &&
			((static_cast<BinaryOp>(def.sub) == BinaryOp::Sub && step == 1) ||
				(static_cast<BinaryOp>(def.sub) == BinaryOp::Add && step == -1)))
			above = def.ops[0];
	}
	for (unsigned up = 0; up < kTestedDominators && block != kNoId; ++up, block = cfg.idom[block])
	{
		if (cfg.pred_count(block) != 1)
			continue;
		const BlockId from = cfg.preds[cfg.pred_first[block]];
		const InstId last = body.blocks[from].last;
		if (last == kNoId || body.instructions[last].op != Opcode::Branch)
			continue;
		const Instruction& branch = body.instructions[last];
		if (!branch.ops[0].is(ValueKind::Temp) || branch.ops[1].index == branch.ops[2].index ||
			(branch.ops[1].index != block && branch.ops[2].index != block) ||
			branch.ops[0].index < body.parameter_count || body.temps[branch.ops[0].index].def == kNoId)
			continue;
		const Instruction& test = body.instructions[body.temps[branch.ops[0].index].def];
		int64_t bound;
		if (test.op != Opcode::Compare || !(test.type == type) || !signed_literal(test.ops[1], bound))
			continue;
		ComparePredicate held = static_cast<ComparePredicate>(test.sub);
		if (branch.ops[1].index != block)
			held = inverted(held);
		// x > bound, or x >= bound: x is at least `least`.
		if ((held != ComparePredicate::Gt && held != ComparePredicate::Ge) ||
			(held == ComparePredicate::Gt && bound == INT64_MAX))
			continue;
		const int64_t least = held == ComparePredicate::Gt ? bound + 1 : bound;
		if ((test.ops[0] == v && least >= 0) || (test.ops[0] == above && least >= 1))
			return true;
	}
	return false;
}

bool unsign_tested_division(FunctionContext& context, BlockId block, Instruction& inst)
{
	FunctionBody& body = context.body;
	if (inst.op != Opcode::Binary || !inst.type.is_integer() || inst.type.kind() == TypeKind::I128 ||
		!inst.ops[1].is(ValueKind::Integer))
		return false;
	const BinaryOp op = static_cast<BinaryOp>(inst.sub);
	const Literal by = normalize_integer(inst.type, body.literals[inst.ops[1].index]);
	const uint64_t sign = static_cast<uint64_t>(1) << (lowir::integer_bits(inst.type.kind()) - 1);
	if ((op != BinaryOp::Div && op != BinaryOp::Mod) || by.low < 2 || by.low >= sign || (by.low & (by.low - 1)) != 0 ||
		!tested_not_negative(context, block, inst.ops[0]))
		return false;
	unsigned shift = 0;
	while ((static_cast<uint64_t>(1) << shift) != by.low)
		++shift;
	inst.sub = static_cast<uint8_t>(op == BinaryOp::Div ? BinaryOp::UShr : BinaryOp::And);
	inst.ops[1] = integer_value(body, Literal{ op == BinaryOp::Div ? shift : by.low - 1, 0 });
	inst.flags = static_cast<decltype(inst.flags)>(inst.flags & ~(IF_EXACT | IF_NO_WRAP));
	return true;
}

bool affine_difference(
	const FunctionBody& body, IntegerPatternFacts& facts, Value x, Value y, Type type, uint64_t& difference)
{
	if (!type.is_integer() || type.kind() == TypeKind::I128)
		return false;
	Value root[2] = { x, y };
	uint64_t scale[2] = { 1, 1 }, offset[2] = { 0, 0 };
	for (unsigned side = 0; side < 2; ++side)
		for (unsigned step = 0; step < 4; ++step)
		{
			const Value v = root[side];
			const Instruction* def = v.is(ValueKind::Temp) && v.index >= body.parameter_count &&
					body.temps[v.index].def != kNoId
				? &body.instructions[body.temps[v.index].def]
				: nullptr;
			if (def == nullptr || def->op != Opcode::Binary || def->type != type || !def->ops[1].is(ValueKind::Integer))
				break;
			const uint64_t c = body.literals[def->ops[1].index].low;
			const BinaryOp op = static_cast<BinaryOp>(def->sub);
			if (op == BinaryOp::Add || op == BinaryOp::Sub)
				offset[side] += (op == BinaryOp::Add ? c : 0 - c) * scale[side];
			else if (op == BinaryOp::Mul)
				scale[side] *= c;
			else if (op == BinaryOp::Shl && c < 64)
				scale[side] <<= c;
			else
				break;
			root[side] = facts.resolve(def->ops[0]);
		}
	const unsigned width = 8 * storage_bytes(type);
	const uint64_t mask = width >= 64 ? ~uint64_t(0) : (uint64_t(1) << width) - 1;
	if (!(root[0] == root[1]) || ((scale[0] ^ scale[1]) & mask) != 0)
		return false;
	difference = (offset[0] - offset[1]) & mask;
	return true;
}

bool index_difference(const FunctionBody& body, IntegerPatternFacts& facts, const Instruction& inst, int64_t& bytes)
{
	const Value x = facts.resolve(inst.ops[0]), y = facts.resolve(inst.ops[1]);
	if (!x.is(ValueKind::Temp) || !y.is(ValueKind::Temp) || x.index < body.parameter_count ||
		y.index < body.parameter_count || body.temps[x.index].def == kNoId || body.temps[y.index].def == kNoId)
		return false;
	const Instruction &a = body.instructions[body.temps[x.index].def], &b = body.instructions[body.temps[y.index].def];
	if (a.op != Opcode::Index || b.op != Opcode::Index || storage_bytes(a.type) != storage_bytes(b.type) ||
		!a.ops[1].is(ValueKind::Temp) || !b.ops[1].is(ValueKind::Temp))
		return false;
	const Type index_type = body.temps[a.ops[1].index].type;
	const Located ra = locate(body, a.ops[0]), rb = locate(body, b.ops[0]);
	uint64_t difference = 0;
	if (integer_bits(index_type.kind()) != 64 || body.temps[b.ops[1].index].type != index_type || !ra.known ||
		!rb.known || !(ra.root == rb.root) ||
		!affine_difference(body, facts, facts.resolve(a.ops[1]), facts.resolve(b.ops[1]), index_type, difference))
		return false;
	bytes = ra.offset - rb.offset + static_cast<int64_t>(difference) * static_cast<int64_t>(storage_bytes(a.type));
	return true;
}

bool simplify_pointer_distance(FunctionBody& body, IntegerPatternFacts& facts, BlockId block, InstId& prev, InstId id)
{
	const Instruction seen = body.instructions[id];
	if (seen.op != Opcode::Binary || seen.type.kind() != TypeKind::I64 ||
		static_cast<BinaryOp>(seen.sub) != BinaryOp::Shr || (seen.flags & IF_EXACT) == 0)
		return false;
	const Instruction* difference = &seen;
	uint64_t stride = 1;
	if (seen.type.kind() == TypeKind::I64 && static_cast<BinaryOp>(seen.sub) == BinaryOp::Shr &&
		(seen.flags & IF_EXACT) != 0 && seen.ops[1].is(ValueKind::Integer) &&
		body.literals[seen.ops[1].index].low < 63 && seen.ops[0].is(ValueKind::Temp) &&
		body.temps[seen.ops[0].index].def != kNoId)
	{
		stride = uint64_t(1) << body.literals[seen.ops[1].index].low;
		difference = &body.instructions[body.temps[seen.ops[0].index].def];
	}
	if (!difference->type.is_pointer() || static_cast<BinaryOp>(difference->sub) != BinaryOp::Sub ||
		difference->op != Opcode::Binary)
		return false;
	Value a = difference->ops[0], b = difference->ops[1];
	PointerDistance proof(body, facts, stride);
	if (!proof.collect(a, false) || !proof.collect(b, true) || !(a == b) ||
		!(a.is(ValueKind::Temp) || a.is(ValueKind::Symbol) || a.is(ValueKind::Slot)))
		return false;
	const Value value = proof.emit(block, prev, seen.location);
	Instruction& changed = body.instructions[id];
	changed.op = Opcode::Copy;
	changed.type = Type::scalar(TypeKind::I64);
	changed.sub = 0;
	changed.ops[0] = value;
	changed.ops[1] = Value::none();
	changed.flags = 0;
	return true;
}

uint64_t infer_return_power_bits(const Program& program, SymbolId id)
{
	const Symbol& symbol = program.symbols[id];
	if (symbol.kind != SymbolKind::FunctionDefinition || (symbol.metadata.flags & SF_REPLACEABLE) != 0 ||
		(symbol.metadata.binding != ir_model::SBM_INTERNAL && symbol.metadata.binding != ir_model::SBM_STRONG))
		return 0;
	const Function& function = program.functions[symbol.detail];
	const Type type = program.signatures[function.signature].result;
	if (function.body == nullptr || !type.is_integer() || type.kind() == TypeKind::I128 ||
		function.body->layout.size() > 128)
		return 0;
	unsigned budget = 512;
	uint64_t out = 0;
	for (BlockId b : function.body->layout)
	{
		const InstId last = function.body->blocks[b].last;
		if (last == kNoId || function.body->instructions[last].op != Opcode::Return)
			continue;
		const Instruction& ret = function.body->instructions[last];
		const uint64_t powers = ret.type == type ? returned_powers(*function.body, ret.ops[0], type, budget) : 0;
		if (powers == 0)
			return 0;
		out |= powers;
	}
	return out;
}

bool simplify_integer_arithmetic(FunctionBody& body, const std::vector<uint32_t>& uses, IntegerPatternFacts& facts,
	BlockId block, InstId& previous, InstId instruction)
{
	IntegerPatterns patterns(body, uses, facts);
	const BinaryOp op = static_cast<BinaryOp>(body.instructions[instruction].sub);
	return (op == BinaryOp::Mul || op == BinaryOp::Shl)
		? patterns.round_power_alignment(block, previous, instruction)
		: patterns.variable_power_division(block, previous, instruction);
}

bool merge_divisions(FunctionBody& body, Instruction& inst)
{
	const BinaryOp op = static_cast<BinaryOp>(inst.sub);
	if (inst.op != Opcode::Binary || (op != BinaryOp::Div && op != BinaryOp::UDiv) || !inst.type.is_integer() ||
		!inst.ops[0].is(ValueKind::Temp) || inst.ops[0].index < body.parameter_count ||
		body.temps[inst.ops[0].index].def == kNoId)
		return false;
	const Instruction& def = body.instructions[body.temps[inst.ops[0].index].def];
	const BinaryOp inner = static_cast<BinaryOp>(def.sub);
	const unsigned width = lowir::integer_bits(inst.type.kind());
	Constant cx, cy;
	Literal a, b;
	if (def.op != Opcode::Binary || def.type != inst.type || width == 0 || width > 64 ||
		!literal_constant(body, def.ops[1], cx) || !literal_constant(body, inst.ops[1], cy) ||
		!integer_bits(inst.type, cx, a) || !integer_bits(inst.type, cy, b) || a.high != 0 || b.high != 0)
		return false;
	const uint64_t all = width == 64 ? ~uint64_t(0) : (uint64_t(1) << width) - 1;
	uint64_t factor = a.low;
	bool unsigned_quotient = true;
	if (inner == BinaryOp::UShr && a.low != 0 && a.low < width)
		factor = uint64_t(1) << a.low;
	else if (inner != BinaryOp::UDiv || (op == BinaryOp::Div && a.low < 2))
	{
		if (inner != BinaryOp::Div || op != BinaryOp::Div)
			return false;
		unsigned_quotient = false;
	}
	const uint64_t high = unsigned_quotient ? all : all >> 1;
	if (factor == 0 || b.low == 0 || factor > high || b.low > high || factor > high / b.low)
		return false;
	inst.sub = static_cast<uint8_t>(unsigned_quotient ? BinaryOp::UDiv : BinaryOp::Div);
	inst.ops[0] = def.ops[0];
	inst.ops[1] = integer_value(body, Literal{ factor * b.low, 0 });
	inst.flags &= static_cast<uint8_t>(~(IF_NO_WRAP | IF_EXACT));
	return true;
}

// C++ signed division truncates toward zero. Some callers correct both the
// quotient and the remainder to give a nonnegative remainder. For a positive
// power of two, arithmetic shift and low-bit extraction give that pair
// directly, even when the dividend is negative.
bool simplify_floor_correction(FunctionContext& context, BlockId block, InstId& prev, InstId id)
{
	FunctionBody& body = context.body;
	const Instruction select = body.instructions[id];
	const auto producer = [&](Value v) -> const Instruction* {
		return v.is(ValueKind::Temp) && v.index >= body.parameter_count && body.temps[v.index].def != kNoId
			? &body.instructions[body.temps[v.index].def]
			: nullptr;
	};
	const Instruction* test = producer(select.ops[0]);
	if (test == nullptr || test->op != Opcode::Compare ||
		(test->type.kind() != TypeKind::I64 && test->type.kind() != TypeKind::I32))
		return false;
	const Type type = test->type;
	const auto pred = static_cast<ComparePredicate>(test->sub);
	Constant zero;
	if ((pred != ComparePredicate::Lt && pred != ComparePredicate::Ge) || !literal_constant(body, test->ops[1], zero) ||
		!is_integer(type, zero, 0))
		return false;
	const Value rem_value = test->ops[0];
	const Instruction* rem = producer(rem_value);
	if (rem == nullptr || rem->op != Opcode::Binary || rem->type != type)
		return false;
	const Value input = rem->ops[0];
	const Value normal = select.ops[pred == ComparePredicate::Lt ? 2 : 1];
	const Value adjusted = select.ops[pred == ComparePredicate::Lt ? 1 : 2];
	const Instruction* amount = nullptr;
	if (rem->sub == static_cast<unsigned>(BinaryOp::Sub))
	{
		const auto* product = producer(rem->ops[1]);
		if (product == nullptr || product->op != Opcode::Binary ||
			product->sub != static_cast<unsigned>(BinaryOp::Mul) || product->type != type)
			return false;
		amount = producer(product->ops[0]);
		Constant factor, divisor;
		if (amount == nullptr || amount->op != Opcode::Binary || amount->type != type ||
			amount->sub != static_cast<unsigned>(BinaryOp::Div) || !(amount->ops[0] == input) ||
			!literal_constant(body, product->ops[1], factor) || !literal_constant(body, amount->ops[1], divisor) ||
			!same_constant(type, factor, divisor))
			return false;
	}
	else if (rem->sub != static_cast<unsigned>(BinaryOp::Mod))
		return false;
	Constant divisor;
	Literal scale;
	if (!literal_constant(body, (amount ? amount : rem)->ops[1], divisor) || !integer_bits(type, divisor, scale) ||
		scale.high || scale.low < 2 || (scale.low & (scale.low - 1)) != 0)
		return false;
	const auto* corrected = producer(adjusted);
	if (corrected == nullptr)
		return false;
	Instruction replacement;
	if (select.type == type && normal == rem_value)
	{
		Constant bias;
		if (corrected->op != Opcode::Binary || corrected->sub != static_cast<unsigned>(BinaryOp::Add) ||
			corrected->type != type || !(corrected->ops[0] == rem_value) ||
			!literal_constant(body, corrected->ops[1], bias) || !same_constant(type, bias, divisor))
			return false;
		replacement = make_instruction(Opcode::Binary, type);
		replacement.sub = static_cast<uint8_t>(BinaryOp::And);
		replacement.ops[0] = input;
		replacement.ops[1] = integer_value(body, Literal{ scale.low - 1, 0 });
	}
	else
	{
		const auto* address = producer(normal);
		if (!select.type.is_pointer() || corrected->op != Opcode::Index || address == nullptr ||
			address->op != Opcode::Index || !(corrected->ops[0] == normal))
			return false;
		Type element = address->type;
		uint64_t bytes = storage_bytes(element);
		const uint64_t unit = storage_bytes(corrected->type);
		const auto* quotient = producer(address->ops[1]);
		// Before index-scale folding, lowering often indexes bytes using a
		// separately scaled quotient. An i64 product preserves the same
		// 64-bit address arithmetic as the typed index.
		if (quotient != nullptr && quotient->op == Opcode::Binary && quotient->type.kind() == TypeKind::I64 &&
			quotient->sub == static_cast<unsigned>(BinaryOp::Mul))
		{
			Constant factor;
			Literal multiplier;
			const uint64_t max_element_bytes = (uint64_t(1) << 48) - 1;
			if (bytes == 0 || !literal_constant(body, quotient->ops[1], factor) ||
				!integer_bits(quotient->type, factor, multiplier) || multiplier.high != 0 || multiplier.low == 0 ||
				multiplier.low > max_element_bytes / bytes)
				return false;
			bytes *= multiplier.low;
			element = Type::object(bytes, 0);
			quotient = producer(quotient->ops[0]);
		}
		Constant step, by;
		if (unit == 0 || bytes == 0 || bytes > INT64_MAX || bytes % unit || quotient == nullptr ||
			quotient->op != Opcode::Binary || quotient->sub != static_cast<unsigned>(BinaryOp::Div) ||
			quotient->type != type || !(quotient->ops[0] == input) || !literal_constant(body, quotient->ops[1], by) ||
			!same_constant(type, by, divisor) || !literal_constant(body, corrected->ops[1], step) ||
			!is_integer(Type::scalar(TypeKind::I64), step, -static_cast<int64_t>(bytes / unit)))
			return false;
		replacement = make_instruction(Opcode::Index, element);
		replacement.ops[0] = address->ops[0];
		Instruction shift = make_instruction(Opcode::Binary, type);
		shift.location = select.location;
		shift.sub = static_cast<uint8_t>(BinaryOp::Shr);
		shift.ops[0] = input;
		shift.ops[1] = integer_value(body, Literal{ static_cast<uint64_t>(__builtin_ctzll(scale.low)), 0 });
		const InstId made = append_instruction(body, shift);
		const TempId value = append_temp(body, type, made);
		body.instructions[made].result = value;
		insert_after(body, block, prev, made);
		prev = made;
		replacement.ops[1] = Value::temp(value);
	}
	replacement.location = select.location;
	replacement.result = select.result;
	replacement.next = select.next;
	body.instructions[id] = replacement;
	return true;
}

// A scalar extraction from an ABI two-word pack needs only its half.
bool simplify_packed_wide_part(FunctionBody& body, Instruction& inst, bool truncation)
{
	const Type type = truncation ? convert_source_type(inst) : inst.type;
	const auto producer = [&](Value v) -> const Instruction* {
		return v.is(ValueKind::Temp) && v.index >= body.parameter_count && body.temps[v.index].def != kNoId
			? &body.instructions[body.temps[v.index].def]
			: nullptr;
	};
	if (truncation && storage_bytes(inst.type) > 8)
		return false;
	auto count64 = [&](Value v) {
		Constant value;
		return literal_constant(body, v, value) && value.bits.low == 64 && value.bits.high == 0;
	};
	if (!truncation && !count64(inst.ops[1]))
		return false;
	auto zero_half = [&](Value v, bool high) {
		Constant value;
		if (literal_constant(body, v, value))
			return (high ? value.bits.high : value.bits.low) == 0;
		const Instruction* d = producer(v);
		if (d == nullptr || d->type != type)
			return false;
		if (high && d->op == Opcode::Convert && static_cast<ConvertOp>(d->sub) == ConvertOp::ZExt &&
			convert_source_type(*d).is_integer() && storage_bytes(convert_source_type(*d)) <= 8)
			return true;
		return d->op == Opcode::Binary && count64(d->ops[1]) &&
			static_cast<BinaryOp>(d->sub) == (high ? BinaryOp::UShr : BinaryOp::Shl);
	};
	const Instruction* d = producer(inst.ops[0]);
	if (d == nullptr || d->type != type || d->op != Opcode::Binary)
		return false;
	if (!truncation && static_cast<BinaryOp>(d->sub) == BinaryOp::Shl && count64(d->ops[1]) &&
		zero_half(d->ops[0], true))
	{
		inst.op = Opcode::Copy;
		inst.ops[0] = d->ops[0];
		inst.ops[1] = Value::none();
		inst.sub = 0;
		inst.flags = 0;
		inst.immediate = 0;
		return true;
	}
	if (static_cast<BinaryOp>(d->sub) != BinaryOp::Or)
		return false;
	for (unsigned k = 0; k < 2; ++k)
		if (zero_half(d->ops[k], !truncation))
		{
			inst.ops[0] = d->ops[1 - k];
			return true;
		}
	return false;
}

Value projected_or_input(const FunctionBody& body, IntegerPatternFacts& facts, Value input, Type type, uint64_t kept)
{
	const unsigned width = lowir::integer_bits(type.kind());
	Value source = input, value = input;
	for (unsigned step = 0; step < 8; ++step)
	{
		const InstId id = value.is(ValueKind::Temp) ? body.temps[value.index].def : kNoId;
		if (id == kNoId)
			break;
		const Instruction* def = &body.instructions[id];
		if (!def->type.is_integer() || lowir::integer_bits(def->type.kind()) != width)
			break;
		if (def->op == Opcode::Copy && def->ops[0].is(ValueKind::Temp))
		{
			const Type from = body.temps[def->ops[0].index].type;
			if (!from.is_integer() || lowir::integer_bits(from.kind()) != width)
				break;
			value = def->ops[0];
			continue;
		}
		if (def->op != Opcode::Binary || static_cast<BinaryOp>(def->sub) != BinaryOp::Or)
			break;
		if ((facts.possible_bits(def->ops[0], def->type) & kept) == 0)
			value = def->ops[1];
		else if ((facts.possible_bits(def->ops[1], def->type) & kept) == 0)
			value = def->ops[0];
		else
			break;
		source = value;
	}
	return source;
}

} // namespace opt
