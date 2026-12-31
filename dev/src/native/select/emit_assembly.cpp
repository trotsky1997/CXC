#include "native/select/function_selector.h"

#include "lowir/assembly.h"
#include "native/backend_error.h"
#include <utility>

namespace native {
namespace {

struct Capture
{
	int32_t address = 0;
	int32_t value = 0;
};

struct WideInput
{
	Reg reg;
	Operand saved;
	unsigned bytes;
};

bool floating(lowir::Type type)
{
	return type.is_float() || type.is_vector();
}

lowir::TypeKind transfer_type(lowir::Type type, Reg reg)
{
	const lowir::TypeKind object = integer_assembly_object(type);
	if (object != lowir::TypeKind::Void)
		return object;
	if (type.is_vector())
		return lowir::TypeKind::V128;
	if (type.is_float() || assembly_vector_register(reg))
		return register_bytes(type.kind()) <= 4 ? lowir::TypeKind::F32 : lowir::TypeKind::F64;
	return type.kind();
}

unsigned capture_bytes(lowir::Type type, Reg reg)
{
	const unsigned bytes = wide_assembly_operand(type) ? type.bytes
		: type.is_vector()                             ? 16
													   : register_bytes(transfer_type(type, reg));
	return assembly_vector_register(reg) && bytes < 4 ? 4 : bytes;
}

} // namespace

AssemblyEnvironment& FunctionSelector::assembly_environment() const
{
	if (!assembly_environment_)
		assembly_environment_.reset(new AssemblyEnvironment(program_));
	return *assembly_environment_;
}

const std::shared_ptr<const AssemblyPlan>& FunctionSelector::assembly_plan(const lowir::Instruction& inst) const
{
	const uint32_t index = static_cast<uint32_t>(&inst - body_->instructions.data());
	std::shared_ptr<const AssemblyPlan>& plan = assembly_plans_[index];
	if (!plan)
	{
		std::vector<lowir::Value> arguments(inst.extra_count);
		for (uint32_t i = 0; i < inst.extra_count; ++i)
			arguments[i] = resolve(body_->operands[inst.extra_first + i]);
		plan = bind_assembly(*program_.assembly, static_cast<uint32_t>(inst.immediate), *body_, arguments,
			assembly_environment(), assembly_target_, kernel_model_ ? &program_ : nullptr, code16gcc_);
	}
	return plan;
}

Operand FunctionSelector::assembly_input(
	const lowir::AssemblyOperand& operand, lowir::Value value, Reg reg, bool memory)
{
	using lowir::TypeKind;
	if (!memory && wide_assembly_operand(operand.type))
		return wide_assembly_input(operand, value);
	const TypeKind transfer = memory ? TypeKind::Ptr : transfer_type(operand.type, reg);
	const lowir::Type input_type = memory || operand.input_storage ? lowir::Type::scalar(TypeKind::Ptr) : operand.type;
	Operand source = memory_value_operand(value, input_type);
	if (operand.input_storage && !memory)
	{
		load_into(select_scratch_, source, TypeKind::Ptr);
		const Reg scratch = floating(operand.type) ? XMM15 : emit_scratch_;
		const TypeKind stored = operand.type.is_object() ? transfer : operand.type.kind();
		Inst& load = emit2(floating(operand.type) ? Op::FMov : Op::Load, stored, Operand::make_reg(scratch),
			Operand::make_mem(select_scratch_, 0));
		if ((operand.flags & asm_model::AO_VOLATILE) != 0)
			load.flags |= MF_VOLATILE;
		source = Operand::make_reg(scratch);
	}
	// Capture inputs before setting any physical assembly register. The
	// ordinary parallel-move scratch registers may themselves be operands.
	const unsigned bytes = transfer == TypeKind::V128 ? 16
		: transfer == TypeKind::Ptr                   ? stack_word()
													  : register_bytes(transfer);
	const Operand saved = Operand::make_frame(frame_alloc(bytes, bytes));
	Move capture;
	capture.dst = saved;
	capture.src = source;
	capture.type = transfer;
	capture.src_type = memory || operand.input_storage || operand.type.is_object() ? transfer : operand.type.kind();
	// An elided integer extension can use a narrower temporary in its
	// normalized register form. Its spilled home still has its own width.
	if (source.kind == OperandKind::Mem && (memory || !operand.input_storage) && value.kind == lowir::ValueKind::Temp)
	{
		const lowir::Type stored = body_->temps[value.index].type;
		if (stored.is_integer() && register_bytes(stored.kind()) < register_bytes(capture.src_type))
			capture.src_type = stored.kind();
	}
	emit_move(capture);
	return saved;
}

void FunctionSelector::emit_assembly_effect(
	const lowir::Instruction& inst, const std::shared_ptr<const AssemblyPlan>& plan, int32_t exit)
{
	using namespace asm_model;
	using lowir::TypeKind;
	const lowir::AssemblyTemplate& definition = program_.assembly->templates[plan->definition];
	if (!out_->assembly)
		out_->assembly = std::make_shared<AssemblySites>();
	const uint32_t site = static_cast<uint32_t>(out_->assembly->plans.size());
	out_->assembly->plans.push_back(plan);
	Inst& effect = plan->exit_operand == lowir::kNoId
		? emit1(Op::Asm, TypeKind::Void, Operand::make_imm(site))
		: emit2(Op::Asm, TypeKind::Void, Operand::make_imm(site), Operand::make_frame(exit));
	effect.aux = plan->reads;
	effect.aux2 = plan->writes;
	const bool calls = !plan->unwind_calls.empty();
	if (calls)
	{
		if (eh_model_ != EhModel::Host)
			throw BackendError("unwinding inline assembly calls require the host exception ABI");
		effect.eh = eh_.eh_sites_[&inst - body_->instructions.data()];
	}
	effect.sub = static_cast<uint8_t>(((definition.state_read & AS_CONDITION_FLAGS) != 0 ? 1 : 0) |
		((calls || (definition.state_write & AS_CONDITION_FLAGS) != 0) ? 2 : 0) |
		((calls || (definition.properties & (AP_STACK | AP_RED_ZONE)) != 0) ? 4 : 0));
	written_ |= plan->writes;
	used_callee_saved_ |= plan->writes & callee_saved_gprs_;
}

// A fixed frame address survives every register change in an assembly
// statement. Register-only results can be written there in source order.
Operand FunctionSelector::fixed_assembly_address(lowir::Value value) const
{
	value = resolve(value);
	if (value.kind == lowir::ValueKind::Temp)
	{
		const uint32_t address = temps_[value.index].addr;
		if (address != lowir::kNoId)
		{
			const AddrExpr& expr = addrs_[address];
			if (expr.kind == AddrExpr::Frame && expr.index == lowir::kNoId)
				return frame_home_operand(slot_offset_[expr.base], static_cast<int32_t>(expr.disp));
		}
	}
	return Operand();
}

bool FunctionSelector::direct_assembly(const lowir::Instruction& inst, const std::shared_ptr<const AssemblyPlan>& plan)
{
	using namespace asm_model;
	using lowir::TypeKind;
	const lowir::AssemblyModule& module = *program_.assembly;
	const lowir::AssemblyTemplate& definition = module.templates[plan->definition];
	if (plan->exit_operand != lowir::kNoId || (plan->writes & reserved_gprs(*out_)) != 0 ||
		!plan->second_registers.empty())
		return false;
	Operand destinations[64];
	moves_.clear();
	uint32_t initialized = 0;
	Move inputs[8];
	for (uint32_t i = 0; i < definition.operand_count; ++i)
	{
		const lowir::AssemblyOperand& operand = module.operands[definition.first_operand + i];
		const uint8_t location = plan->locations[i];
		if ((location & (AL_IMMEDIATE | AL_SYMBOL)) != 0)
			continue;
		const Reg reg = plan->registers[i];
		if (reg >= 8 || (operand.flags & (AO_FLAG | AO_EXIT_TAG)) != 0)
			return false;
		const lowir::Type type = operand.type;
		if (!type.is_integer() && !type.is_pointer())
			return false;
		if (operand.output != lowir::kNoId && location != AL_MEMORY)
		{
			destinations[i] = fixed_assembly_address(body_->operands[inst.extra_first + operand.output]);
			if (!destinations[i].is_mem())
				return false;
		}
		if (operand.input == lowir::kNoId && location != AL_MEMORY)
			continue;
		const lowir::AssemblyOperand& source = module.operands[definition.first_operand + plan->sources[i]];
		const bool memory = location == AL_MEMORY;
		if (!memory && source.input_storage)
			return false;
		const uint32_t input = memory && !source.input_storage ? operand.output : source.input;
		const lowir::Value value = resolve(body_->operands[inst.extra_first + input]);
		Move move;
		move.dst = Operand::make_reg(reg);
		move.type = memory ? TypeKind::Ptr : type.kind();
		if (value.is(lowir::ValueKind::Temp) && (temps_[value.index].flags & TF_LAZY))
		{
			move.src = fixed_assembly_address(value);
			move.address = move.src.is_mem();
			if (!move.address)
				return false;
		}
		else if (value.is(lowir::ValueKind::Temp))
		{
			const TempInfo& temp = temps_[value.index];
			if (temp.reg == kNoReg && temp.home == 0)
				return false;
			move.src = temp.reg != kNoReg ? Operand::make_reg(temp.reg) : temp_location(value.index);
			move.src_type = body_->temps[value.index].type.kind();
		}
		else if (value.is(lowir::ValueKind::Integer))
			move.src = imm_for(value, memory ? body_->pointer_type() : type);
		else
			return false;
		const uint32_t bit = 1u << reg;
		if (initialized & bit)
		{
			const Move& prior = inputs[reg];
			if (!(prior.src == move.src) || prior.type != move.type || prior.address != move.address)
				return false;
		}
		else
		{
			inputs[reg] = move;
			moves_.push_back(move);
			initialized |= bit;
		}
	}
	parallel_moves(moves_);
	emit_assembly_effect(inst, plan, 0);
	for (uint32_t i = 0; i < definition.operand_count; ++i)
		if (destinations[i].is_mem())
		{
			const lowir::AssemblyOperand& operand = module.operands[definition.first_operand + i];
			Inst& store = emit2(Op::Store, operand.type.kind(), destinations[i], Operand::make_reg(plan->registers[i]));
			if (operand.flags & AO_VOLATILE)
				store.flags |= MF_VOLATILE;
		}
	for (uint32_t mask = plan->writes; mask != 0; mask &= mask - 1)
		release(static_cast<Reg>(__builtin_ctz(mask)));
	return true;
}

void FunctionSelector::emit_assembly(const lowir::Instruction& inst)
{
	using namespace asm_model;
	using lowir::TypeKind;
	const std::shared_ptr<const AssemblyPlan>& plan = assembly_plan(inst);
	if (i386_ && level_ >= 1 && direct_assembly(inst, plan))
		return;
	const lowir::AssemblyModule& module = *program_.assembly;
	const lowir::AssemblyTemplate& definition = module.templates[plan->definition];
	std::vector<Capture> captures(definition.operand_count);
	bool fixed_outputs = i386_ && level_ >= 1 && plan->exit_operand == lowir::kNoId;
	for (uint32_t i = 0; fixed_outputs && i < definition.operand_count; ++i)
	{
		const lowir::AssemblyOperand& operand = module.operands[definition.first_operand + i];
		if (operand.output == lowir::kNoId || plan->locations[i] == AL_MEMORY)
			continue;
		const Operand address = fixed_assembly_address(body_->operands[inst.extra_first + operand.output]);
		fixed_outputs = address.is_mem() && address.reg == kFrame && address.index == kNoReg &&
			(operand.flags & (AO_FLAG | AO_EXIT_TAG)) == 0 &&
			!assembly_transfer_required(operand.type, plan->registers[i]);
		captures[i].value = address.disp;
	}
	std::vector<WideInput> wide_inputs;
	std::vector<std::pair<Reg, int32_t>> reserved;
	for (uint32_t mask = plan->writes & reserved_gprs(*out_); mask != 0; mask &= mask - 1)
	{
		const Reg reg = static_cast<Reg>(__builtin_ctz(mask));
		const int32_t frame = frame_alloc(stack_word(), stack_word());
		reserved.push_back(std::make_pair(reg, frame));
		emit2(Op::Store, TypeKind::Ptr, Operand::make_frame(frame), Operand::make_reg(reg));
	}
	uint64_t initialized = 0;
	Operand initial[64];
	unsigned initial_bytes[64] = {};
	bool initial_storage[64] = {};
	moves_.clear();
	for (uint32_t i = 0; i < definition.operand_count; ++i)
	{
		const lowir::AssemblyOperand& operand = module.operands[definition.first_operand + i];
		const lowir::AssemblyOperand& source_operand = module.operands[definition.first_operand + plan->sources[i]];
		const bool memory = plan->locations[i] == AL_MEMORY;
		const bool immediate = (plan->locations[i] & (AL_IMMEDIATE | AL_SYMBOL | AL_LABEL)) != 0;
		if (!immediate && plan->registers[i] != kNoReg && (operand.input != lowir::kNoId || memory))
		{
			const uint32_t input = memory && !source_operand.input_storage ? operand.output : source_operand.input;
			const lowir::Value value = resolve(body_->operands[inst.extra_first + input]);
			const Reg reg = plan->registers[i];
			const lowir::Type source_type = memory || source_operand.input_storage ? lowir::Type::scalar(TypeKind::Ptr)
																				   : operand.type;
			const Operand original = memory_value_operand(value, source_type);
			const unsigned bytes = memory ? stack_word() : capture_bytes(source_operand.type, reg);
			const bool storage = memory || source_operand.input_storage;
			if ((initialized & assembly_register_bit(reg)) != 0 &&
				(!(initial[reg] == original) || initial_bytes[reg] != bytes || initial_storage[reg] != storage))
				throw BackendError("assembly matching operands require distinct input captures");
			if ((initialized & assembly_register_bit(reg)) == 0)
			{
				const Reg second = plan->second(i);
				if (second != kNoReg)
				{
					const Operand captured = Operand::make_frame(frame_alloc(8, 4));
					copy_i386_pair(captured, original);
					Move move;
					move.dst = Operand::make_reg(reg);
					move.src = captured;
					move.type = TypeKind::I32;
					moves_.push_back(move);
					move.dst = Operand::make_reg(second);
					move.src = captured.displaced(4);
					moves_.push_back(move);
				}
				else
				{
					const Operand captured = assembly_input(source_operand, value, reg, memory);
					if (!memory && assembly_transfer_required(operand.type, reg))
						wide_inputs.push_back(WideInput{ reg, captured, capture_bytes(operand.type, reg) });
					else
					{
						Move move;
						move.dst = Operand::make_reg(reg);
						move.src = captured;
						move.type = memory ? TypeKind::Ptr : transfer_type(operand.type, reg);
						moves_.push_back(move);
					}
				}
				initial[reg] = original;
				initial_bytes[reg] = bytes;
				initial_storage[reg] = storage;
				initialized |= assembly_register_bit(reg);
			}
		}
		if (operand.output != lowir::kNoId && !memory && !fixed_outputs)
		{
			// Addresses are captured before any assembly writes. Their SSA
			// registers therefore have ordinary input lifetimes; neither a
			// clobber nor an overlapping output can destroy a later address.
			Capture& capture = captures[i];
			capture.address = frame_alloc(stack_word(), stack_word());
			capture.value = frame_alloc(capture_bytes(operand.type, plan->registers[i]),
				operand.type.is_vector() || wide_assembly_operand(operand.type) ? 16
																				: lowir::data_alignment(operand.type));
			Move move;
			move.dst = Operand::make_frame(capture.address);
			const lowir::Value address = resolve(body_->operands[inst.extra_first + operand.output]);
			move.src = memory_value_operand(address, lowir::Type::scalar(TypeKind::Ptr));
			move.type = TypeKind::Ptr;
			emit_move(move);
		}
	}
	for (const Move& move : moves_)
		emit_move(move);
	for (const auto& move : wide_inputs)
		assembly_transfer(move.reg, move.saved, false, move.bytes);
	emit_assembly_effect(inst, plan, plan->exit_operand == lowir::kNoId ? 0 : captures[plan->exit_operand].value);
	// First capture every physical result without changing flags or using
	// scratch registers. Only then may flag capture or output addressing
	// reuse a register that held another result.
	for (uint32_t i = 0; i < definition.operand_count; ++i)
	{
		const lowir::AssemblyOperand& operand = module.operands[definition.first_operand + i];
		if (operand.output != lowir::kNoId && (operand.flags & (AO_FLAG | AO_EXIT_TAG)) == 0 &&
			plan->locations[i] != AL_MEMORY)
		{
			if (plan->second(i) != kNoReg)
			{
				const Operand capture = Operand::make_frame(captures[i].value);
				emit2(Op::Store, TypeKind::I32, capture, Operand::make_reg(plan->registers[i]));
				emit2(Op::Store, TypeKind::I32, capture.displaced(4), Operand::make_reg(plan->second(i)));
			}
			else if (assembly_transfer_required(operand.type, plan->registers[i]))
				assembly_transfer(plan->registers[i], Operand::make_frame(captures[i].value), true,
					capture_bytes(operand.type, plan->registers[i]));
			else
			{
				Inst& store = emit2(floating(operand.type) || is_xmm(plan->registers[i]) ? Op::FMov : Op::Store,
					transfer_type(operand.type, plan->registers[i]), Operand::make_frame(captures[i].value),
					Operand::make_reg(plan->registers[i]));
				if (fixed_outputs && (operand.flags & AO_VOLATILE))
					store.flags |= MF_VOLATILE;
			}
		}
	}
	// Private captures lie outside the over-aligned area. Capture every
	// physical output first, then restore compiler-reserved frame bases
	// before assigning user places. MOV loads preserve the assembly flags.
	for (const std::pair<Reg, int32_t>& saved : reserved)
		emit2(Op::Load, TypeKind::Ptr, Operand::make_reg(saved.first), Operand::make_frame(saved.second));
	for (uint32_t i = 0; i < definition.operand_count; ++i)
	{
		const lowir::AssemblyOperand& operand = module.operands[definition.first_operand + i];
		if (operand.output == lowir::kNoId || (operand.flags & AO_FLAG) == 0)
			continue;
		emit1(Op::Setcc, TypeKind::I64, Operand::make_reg(emit_scratch_)).sub = operand.condition;
		emit2(Op::Movzx, TypeKind::I64, Operand::make_reg(emit_scratch_), Operand::make_reg(emit_scratch_));
		emit2(Op::Store, operand.type.kind(), Operand::make_frame(captures[i].value), Operand::make_reg(emit_scratch_));
	}
	// The frontend's operand order determines assignment order. Aliased
	// places see the final assignment, after every result was captured.
	for (uint32_t i = 0; !fixed_outputs && i < definition.operand_count; ++i)
	{
		const lowir::AssemblyOperand& operand = module.operands[definition.first_operand + i];
		if (operand.output == lowir::kNoId || plan->locations[i] == AL_MEMORY)
			continue;
		load_into(select_scratch_, Operand::make_frame(captures[i].address), TypeKind::Ptr);
		if (plan->second(i) != kNoReg)
		{
			copy_i386_pair(Operand::make_mem(select_scratch_, 0), Operand::make_frame(captures[i].value));
			continue;
		}
		if (wide_assembly_operand(operand.type))
		{
			assembly_transfer(XMM15, Operand::make_frame(captures[i].value), false, operand.type.bytes);
			assembly_transfer(XMM15, Operand::make_mem(select_scratch_, 0), true, operand.type.bytes);
			continue;
		}
		const Reg value = floating(operand.type) ? XMM15 : emit_scratch_;
		const TypeKind stored = operand.type.is_object() ? transfer_type(operand.type, value) : operand.type.kind();
		load_into(value, Operand::make_frame(captures[i].value), stored);
		Inst& store = emit2(floating(operand.type) ? Op::FMov : Op::Store, stored,
			Operand::make_mem(select_scratch_, 0), Operand::make_reg(value));
		if ((operand.flags & AO_VOLATILE) != 0)
			store.flags |= MF_VOLATILE;
	}
	for (uint32_t mask = plan->writes; mask != 0; mask &= mask - 1)
		release(static_cast<Reg>(__builtin_ctz(mask)));
}

} // namespace native
