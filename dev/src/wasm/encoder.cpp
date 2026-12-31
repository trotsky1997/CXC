#include "wasm/encoder.h"

#include "lowir/types.h"

namespace wasm {

ValueType value_type(lowir::Type type)
{
	using lowir::TypeKind;
	switch (type.kind())
	{
	case TypeKind::Void:
		return ValueType::Void;
	case TypeKind::I1:
	case TypeKind::I8:
	case TypeKind::U8:
	case TypeKind::I16:
	case TypeKind::U16:
	case TypeKind::I32:
	case TypeKind::U32:
		return ValueType::I32;
	case TypeKind::Ptr:
		return type.pointer_bytes() == 8 ? ValueType::I64 : ValueType::I32;
	case TypeKind::I64:
		return ValueType::I64;
	case TypeKind::F32:
		return ValueType::F32;
	case TypeKind::F64:
		return ValueType::F64;
	case TypeKind::V128:
		return ValueType::V128;
	default:
		throw WasmError("Wasm value requires wide/aggregate legalization");
	}
}

static void encode_body(const Function& function, Bytes& output, std::vector<Relocation>* relocations, bool expression)
{
	Bytes body;
	uint32_t groups = 0;
	for (uint32_t i = function.parameter_count; i < function.locals.size(); ++i)
		if (i == function.parameter_count || function.locals[i] != function.locals[i - 1])
			++groups;
	if (!expression)
		body.unsigned_leb(groups);
	for (uint32_t i = function.parameter_count; i < function.locals.size();)
	{
		const uint32_t first = i;
		while (i < function.locals.size() && function.locals[i] == function.locals[first])
			++i;
		body.unsigned_leb(i - first);
		body.byte(static_cast<uint8_t>(function.locals[first]));
	}
	std::vector<Relocation> encoded;
	size_t next_relocation = 0;
	for (const Instruction& inst : function.instructions)
	{
		const unsigned opcode = static_cast<unsigned>(inst.op);
		if (opcode > 0xff)
		{
			body.byte(opcode >> 8);
			body.unsigned_leb(opcode & 0xff);
		}
		else
			body.byte(opcode);
		const Immediate form = immediate_form(inst.op);
		if (form == Immediate::Table)
			body.unsigned_leb(inst.operands.count - 1);
		else if (form == Immediate::Types)
			body.unsigned_leb(inst.operands.count);
		for (uint32_t i = 0; i < inst.operands.count; ++i)
		{
			const uint32_t operand = inst.operands.first + i;
			const uint64_t value = function.operands[operand];
			if (relocations != nullptr && next_relocation < function.relocations.size() &&
				function.relocations[next_relocation].offset == operand)
			{
				Relocation relocation = function.relocations[next_relocation++];
				relocation.offset = static_cast<uint32_t>(body.data.size());
				encoded.push_back(relocation);
				const unsigned width = wide_relocation(relocation.kind) ? 10 : 5;
				const bool negative = inst.op == Op::I64Const && static_cast<int64_t>(value) < 0;
				for (unsigned part = 0; part < width; ++part)
				{
					const unsigned bits = part == 9 && negative ? 0x7f : (value >> (7 * part)) & 0x7f;
					body.byte(bits | (part + 1 == width ? 0 : 0x80));
				}
			}
			else if (form == Immediate::Signed || form == Immediate::BlockType ||
				(form == Immediate::TryTable && i == 0))
				body.signed_leb(static_cast<int64_t>(value));
			else if (form == Immediate::Float32 || form == Immediate::Float64)
				body.fixed(value, form == Immediate::Float32 ? 4 : 8);
			else if (form == Immediate::Bytes16 || form == Immediate::Shuffle || form == Immediate::Lane ||
				form == Immediate::Byte || (form == Immediate::MemoryLane && i == 2))
				body.byte(static_cast<uint8_t>(value));
			else
				body.unsigned_leb(value);
		}
	}
	if (relocations != nullptr && next_relocation != function.relocations.size())
		throw WasmError("Wasm relocation does not identify an encoded operand");

	if (!expression)
		output.unsigned_leb(body.data.size());
	if (relocations != nullptr)
		for (Relocation relocation : encoded)
		{
			relocation.offset += static_cast<uint32_t>(output.data.size());
			relocations->push_back(relocation);
		}
	output.append(body);
}

void encode_function(const Function& function, Bytes& output, std::vector<Relocation>* relocations)
{
	encode_body(function, output, relocations, false);
}

void encode_expression(const Function& function, Bytes& output)
{
	encode_body(function, output, nullptr, true);
}

} // namespace wasm
