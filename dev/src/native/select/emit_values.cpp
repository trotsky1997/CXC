#include "native/select/function_selector.h"

#include <string>

#include "native/backend_error.h"
#include "native/select/operand_roles.h"
#include "support/internal_error.h"

// Instruction selection for value-producing LowIR instructions, loads and
// stores. Integer registers hold narrow values normalized to 64 bits (sign-
// extended for i8/i16/i32, zero-extended for u8/u16/u32, 0/1 for i1), so
// 64-bit ALU forms are used and results renormalized where an operation
// can leave stale upper bits. A memory right operand (a folded load or a
// frame home) is used directly where x86 accepts one.
namespace native {

using lowir::BinaryOp;
using lowir::ComparePredicate;
using lowir::ConvertOp;
using lowir::Instruction;
using lowir::kNoId;
using lowir::Opcode;
using lowir::Type;
using lowir::TypeKind;
using lowir::UnaryOp;
using lowir::Value;
using lowir::ValueKind;

namespace {

// A floating select's scratch lanes: its compare's mask, and a value that
// is in no register.
const Reg kMaskLanes = static_cast<Reg>(XMM0 + 15);
const Reg kOtherLanes = static_cast<Reg>(XMM0 + 14);

// Whether a narrow result computed at 64 bits already is its canonical
// value: it fits the type non-negatively, an unsigned type below its
// width (fits_ stops there for a wrapped unsigned result).
bool fits_unnormalized_bits(unsigned fits, TypeKind kind)
{
	return fits <= canonical_bits(kind) - (unsigned_narrow(kind) ? 1u : 0u);
}

uint32_t mem_regs(const Operand& op)
{
	uint32_t mask = 0;
	if (op.kind == OperandKind::Mem || op.kind == OperandKind::Reg)
	{
		if (op.reg != kNoReg && op.reg < 32)
			mask |= 1u << op.reg;
		if (op.kind == OperandKind::Mem && op.index != kNoReg)
			mask |= 1u << op.index;
	}
	return mask;
}

} // namespace

// ---------------------------------------------------------------------------
// Results

Reg FunctionSelector::dying_reg(Value value) const
{
	value = resolve(value);
	if (value.kind != ValueKind::Temp)
		return kNoReg;
	const TempInfo& t = temps_[value.index];
	if (t.reg == kNoReg || !dies_here(value.index))
		return kNoReg;
	return t.reg;
}

// The registers of the temps the instruction reads, also through values it
// folds into itself (an address, a compare), which hold no register of their
// own.
uint32_t FunctionSelector::read_registers(const Instruction& inst, unsigned depth) const
{
	uint32_t regs = 0;
	for_each_operand(*body_, inst, [&](const Value& operand, OperandRole) {
		const Value v = resolve(operand);
		if (v.kind != ValueKind::Temp)
			return;
		const TempInfo& t = temps_[v.index];
		if (t.reg != kNoReg)
			regs |= 1u << t.reg;
		else if (depth != 0 && v.index >= body_->parameter_count && !(t.flags & TF_HOMED) &&
			body_->temps[v.index].def != lowir::kNoId)
			regs |= read_registers(body_->instructions[body_->temps[v.index].def], depth - 1);
	});
	return regs;
}

// O1+: with no register free, the block-local value that lives longest goes to
// its home, when it outlives the new value: a value with few reads left pays a
// store and its reloads, and a short one keeps a register.
Reg FunctionSelector::evict_for(const Instruction& inst, uint32_t exclude)
{
	const TempInfo& t = temps_[inst.result];
	if (level_ < 1 || (t.flags & TF_GLOBAL) || t.block != block_ || t.last <= t.def)
		return kNoReg;
	const uint32_t pool = t.cls == VClass::Xmm ? kAllocatableXmms
		: t.cls == VClass::Gpr                 ? allocatable_gprs_ | (rbp_free_ ? 1u << RBP : 0u)
											   : 0;
	uint32_t open = pool & occupied_ & ~t.forbid & ~pinned_ & ~exclude & ~excluded_ & ~read_registers(inst, 3);
	Reg victim = kNoReg;
	int32_t latest = t.last;
	for (; open != 0; open &= open - 1)
	{
		const Reg r = static_cast<Reg>(__builtin_ctz(open));
		const uint32_t held = owner_[r];
		if (held == kNoId || held < body_->parameter_count)
			continue;
		const TempInfo& h = temps_[held];
		if (h.reg == r && h.greg == kNoReg && !(h.flags & TF_GLOBAL) && h.block == block_ && h.last > latest)
		{
			victim = r;
			latest = h.last;
		}
	}
	if (victim == kNoReg)
		return kNoReg;
	const uint32_t held = owner_[victim];
	const Operand home = frame_home_operand(home_of(held));
	const TypeKind kind = body_->temps[held].type.kind();
	if (is_xmm(victim))
		emit2(Op::FMov, kind, home, Operand::make_reg(victim));
	else
		emit2(Op::Store, kind, home, Operand::make_reg(victim));
	temps_[held].flags |= TF_HOMED;
	release(victim);
	return victim;
}

Reg FunctionSelector::result_reg(const Instruction& inst, Reg prefer0, Reg prefer1, uint32_t exclude)
{
	const uint32_t temp = inst.result;
	TempInfo& t = temps_[temp];
	release_dying(position_);
	if (t.greg != kNoReg)
	{
		// O1+: bound at its definition (register_allocation.cpp keeps the
		// register free there).
		if (precise_globals_)
		{
			if (owner_[t.greg] != kNoId && owner_[t.greg] != temp)
				throw InternalError("function-level register of t" + std::to_string(temp) + " held by t" +
					std::to_string(owner_[t.greg]) + " at its definition in " +
					program_.spelling(program_.symbols[symbol_].name));
			bind(temp, t.greg);
		}
		++stats_.defined_in_plan;
		return t.greg;
	}
	Reg reg = allocate(temp, exclude, prefer0, prefer1);
	if (reg == kNoReg)
		reg = evict_for(inst, exclude);
	if (reg == kNoReg)
	{
		if (!(t.flags & TF_GLOBAL) && t.last > t.def)
			++stats_.spills;
		else if (t.flags & TF_GLOBAL)
			++stats_.defined_frame;
		t.flags |= TF_HOMED;
		// A result without a register is computed in r10, or in r11 when an
		// operand the instruction still reads (`exclude`) occupies r10.
		if (t.cls == VClass::Xmm)
			return static_cast<Reg>(XMM0 + 14);
		return exclude & (1u << select_scratch_) ? emit_scratch_ : select_scratch_;
	}
	if (t.flags & TF_GLOBAL)
		++stats_.defined_other_register;
	bind(temp, reg);
	return reg;
}

void FunctionSelector::finish_result(const Instruction& inst, Reg reg)
{
	const uint32_t temp = inst.result;
	TempInfo& t = temps_[temp];
	if (t.greg != kNoReg)
		return;
	if (t.flags & (TF_GLOBAL | TF_HOMED))
	{
		const Operand home = frame_home_operand(home_of(temp));
		const TypeKind kind = body_->temps[temp].type.kind();
		if (is_xmm(reg))
			emit2(Op::FMov, kind, home, Operand::make_reg(reg));
		else
			emit2(Op::Store, kind, home, Operand::make_reg(reg));
	}
	if ((t.flags & TF_HOMED) || t.last <= t.def)
	{
		if (t.reg == reg && owner_[reg] == temp)
			release(reg);
		t.reg = kNoReg;
	}
}

void FunctionSelector::normalize_result(const Instruction& inst, Reg reg, TypeKind type)
{
	if (low_read(inst.result))
		return;
	// A local same-width store or ABI return consumes the wrapping result's
	// own bits. The baseline selector needs no whole-function analysis to
	// avoid extending those bits only to discard the extension immediately.
	// i1 still needs its mask: its byte carrier is wider than its value.
	const TempInfo& t = temps_[inst.result];
	if (type != TypeKind::I1 && narrow_integer(type) && t.uses == 1 && t.user != kNoId &&
		inst_block_[t.user] == block_ && pos_[t.user] == position_ + 1)
	{
		const Instruction& user = body_->instructions[t.user];
		const Value self = Value::temp(inst.result);
		const Value destination = resolve(user.ops[1]);
		const bool stored = user.op == Opcode::Store && !(destination == self) &&
			(destination.kind != ValueKind::Slot || slot_state_[destination.index] != SS_PROMOTED);
		if ((stored || user.op == Opcode::Return) && user.type.kind() == type && resolve(user.ops[0]) == self)
			return;
	}
	normalize(reg, type);
}

void FunctionSelector::normalize(Reg reg, TypeKind type)
{
	// O1+: `mov reg, src` just emitted in this block and an extension of
	// reg become one extending move (`zext.u32 reg, src`: mov r32, r32).
	if (level_ >= 1 && type != TypeKind::I1 && narrow_integer(type) && out_->insts.size() > out_->blocks.back().first)
	{
		Inst& last = out_->insts.back();
		if (last.op == Op::Mov && last.nops == 2 && last.ops[0].kind == OperandKind::Reg && last.ops[0].reg == reg &&
			last.ops[1].kind == OperandKind::Reg && !is_xmm(last.ops[1].reg))
		{
			last.op = signed_integer(type) ? Op::Sext : Op::Zext;
			last.type = type;
			return;
		}
	}
	switch (type)
	{
	case TypeKind::I8:
	case TypeKind::I16:
	case TypeKind::I32:
		emit1(Op::Sext, type, Operand::make_reg(reg));
		break;
	case TypeKind::U8:
	case TypeKind::U16:
	case TypeKind::U32:
		emit1(Op::Zext, type, Operand::make_reg(reg));
		break;
	case TypeKind::I1:
		emit2(Op::And, TypeKind::I64, Operand::make_reg(reg), Operand::make_imm(1));
		break;
	default:
		break;
	}
}

Operand FunctionSelector::memory_result(const Instruction& inst)
{
	return frame_home_operand(home_of(inst.result));
}

void FunctionSelector::copy_i386_pair(const Operand& to, const Operand& from)
{
	if (from.is_imm() || from.is_reg())
	{
		const Operand low = from.is_reg() ? from : Operand::make_imm(static_cast<int32_t>(from.imm));
		const uint64_t high = from.is_reg() ? 0 : static_cast<uint64_t>(from.imm) >> 32;
		emit2(Op::Store, TypeKind::I32, to, low);
		emit2(Op::Store, TypeKind::I32, to.displaced(4), Operand::make_imm(static_cast<int32_t>(high)));
	}
	else if (!(to == from))
	{
		Inst& copy = emit2(Op::CopyBytes, TypeKind::Void, to, from);
		copy.aux = 8;
		copy.aux2 = 4;
	}
}

void FunctionSelector::store_result_memory(const Instruction& inst, const Operand& src, TypeKind type)
{
	const Operand home = memory_result(inst);
	if (i386_ && type == TypeKind::I64)
		copy_i386_pair(home, src);
	else if (type == TypeKind::F80)
		emit2(Op::FMov, TypeKind::F80, home, src);
	else if (type == TypeKind::I128)
	{
		Inst& mir = emit3(Op::Wide, TypeKind::I128, home, src, Operand());
		mir.sub = static_cast<uint8_t>(WideOp::Move);
		mir.nops = 2;
	}
	else
	{
		Inst& mir = emit2(Op::CopyBytes, TypeKind::Void, home, src);
		const Type t = body_->temps[inst.result].type;
		mir.aux = static_cast<uint32_t>(value_bytes(t));
		mir.aux2 = value_align(t);
	}
}

// ---------------------------------------------------------------------------
// Dispatch

void FunctionSelector::emit_inst(uint32_t id)
{
	const Instruction& inst = body_->instructions[id];
	position_ = pos_[id];
	location_ = inst.location;
	if (!live(id))
		return;
	// (An atomic operation the branch tests runs where it stands: only its
	// result register goes, fuse_atomic.)
	if (inst.result != kNoId &&
		(temps_[inst.result].flags &
			(TF_ALIAS | TF_DEAD | TF_LAZY | TF_FOLDED | TF_FUSED | TF_TESTED | TF_ROTATED | TF_RMW)) &&
		inst.op != Opcode::AtomicCompareExchange && inst.op != Opcode::AtomicAddFetch)
		return;
	switch (inst.op)
	{
	case Opcode::Const:
	case Opcode::Phi:
		break;
	case Opcode::Copy:
		emit_copy(inst);
		break;
	case Opcode::Addr:
		emit_addr(inst);
		break;
	case Opcode::Load:
	case Opcode::AtomicLoad:
		if (inst.op == Opcode::AtomicLoad && inst.type.kind() == TypeKind::I128)
			emit_atomic(inst);
		else
			emit_load(inst);
		break;
	case Opcode::Store:
		emit_store(inst);
		break;
	case Opcode::Index:
		emit_index(inst);
		break;
	case Opcode::Unary:
		emit_unary(inst);
		break;
	case Opcode::Binary:
	case Opcode::FenvBinary:
		emit_binary(inst);
		break;
	case Opcode::Compare:
	case Opcode::FenvCompare:
	case Opcode::FenvCompareSignal:
		emit_compare(inst);
		break;
	case Opcode::Select:
		emit_select(inst);
		break;
	case Opcode::Convert:
	case Opcode::FenvConvert:
		emit_convert(inst);
		break;
	case Opcode::Vector:
		emit_vector(inst);
		break;
	case Opcode::Asm:
		emit_assembly(inst);
		break;
	case Opcode::Call:
		emit_call(id);
		break;
	case Opcode::CopyObject:
	case Opcode::ZeroInit:
		emit_bulk(inst);
		break;
	case Opcode::AtomicStore:
	case Opcode::AtomicAddFetch:
	case Opcode::AtomicExchange:
	case Opcode::AtomicCompareExchange:
	case Opcode::AtomicThreadFence:
	case Opcode::AtomicSignalFence:
		emit_atomic(inst);
		break;
	case Opcode::VaStart:
		emit_va_start(inst);
		break;
	case Opcode::VaArg:
	{
		const Operand list = address_operand(inst.ops[0], select_scratch_);
		if (i386_pair(inst.type))
		{
			emit2(Op::VaArg, inst.type.kind(), memory_result(inst), list);
			break;
		}
		if (temps_[inst.result].cls == VClass::Memory)
		{
			// A host object's binary16 or binary128 argument, its SSE class
			// (binary128's with SSEUP) stated: one XMM slot of the register
			// save area, or the overflow area, into its home; another
			// object, an i128 or a long double by its classes.
			const uint8_t classes = argument_classes(id, 0, nullptr);
			const uint32_t bytes = value_bytes(inst.type);
			TypeKind part = TypeKind::Void;
			if (classes == (static_cast<unsigned>(lowir::OC_STATED) | lowir::EB_SSE) && bytes <= 8)
				part = bytes <= 4 ? TypeKind::F32 : TypeKind::F64;
			else if (classes == (static_cast<unsigned>(lowir::OC_STATED) | lowir::EB_SSE | (lowir::EB_SSEUP << 2)) &&
				bytes == 16)
				part = TypeKind::I128;
			if (part != TypeKind::Void)
			{
				emit2(Op::VaArg, part, memory_result(inst), list);
				break;
			}
			emit_va_arg_object(inst, classes, list);
			break;
		}
		const Reg d = result_reg(inst, kNoReg, kNoReg, mem_regs(list));
		emit2(Op::VaArg, inst.type.kind(), Operand::make_reg(d), list);
		finish_result(inst, d);
		break;
	}
	case Opcode::ReadMxcsr:
	case Opcode::WriteMxcsr:
	{
		const Operand home = Operand::make_frame(frame_alloc(4, 4));
		if (inst.op == Opcode::WriteMxcsr)
		{
			const Operand value = reg_operand(inst.ops[0], Type::scalar(TypeKind::U32), select_scratch_);
			emit2(Op::Store, TypeKind::U32, home, value);
			emit1(Op::WriteMxcsr, TypeKind::U32, home);
		}
		else
		{
			emit1(Op::ReadMxcsr, TypeKind::U32, home);
			const Reg d = result_reg(inst);
			load_into(d, home, TypeKind::U32);
			finish_result(inst, d);
		}
		break;
	}
	case Opcode::FrameAddress:
	{
		const Reg d = result_reg(inst);
		emit2(Op::Mov, TypeKind::Ptr, Operand::make_reg(d), Operand::make_reg(RBP));
		finish_result(inst, d);
		break;
	}
	case Opcode::StackSave:
	{
		const Reg d = result_reg(inst);
		emit1(Op::StackSave, TypeKind::Ptr, Operand::make_reg(d));
		finish_result(inst, d);
		break;
	}
	case Opcode::StackRestore:
	{
		const Operand mark = reg_operand(inst.ops[0], Type::scalar(TypeKind::Ptr), select_scratch_);
		emit1(Op::StackRestore, TypeKind::Void, mark);
		break;
	}
	case Opcode::StackAlloc:
	{
		Operand size = rm_operand(inst.ops[0], Type::scalar(TypeKind::I64), select_scratch_);
		if (size.kind == OperandKind::Imm && (size.imm < 0 || size.imm > 0x7ffffff0ll))
			throw BackendError("constant stack_alloc size exceeds the native stack "
							   "adjustment range");
		if (size.kind != OperandKind::Imm && size.kind != OperandKind::Reg)
		{
			load_into(select_scratch_, size, TypeKind::I64);
			size = Operand::make_reg(select_scratch_);
		}
		// stack_alloc reads its size before writing the result: they may
		// share a scratch register.
		const Reg d = result_reg(inst, kNoReg, kNoReg, mem_regs(size) & allocatable_gprs_);
		emit2(Op::StackAlloc, TypeKind::Void, Operand::make_reg(d), size);
		finish_result(inst, d);
		break;
	}
	case Opcode::Exception:
	{
		if (temps_[inst.result].cls != VClass::Gpr)
			throw BackendError("exception payload of a non-integer type is not supported");
		const Reg d = result_reg(inst);
		// Host EH: the exception object its landing pad stored.
		if (eh_model_ == EhModel::Host)
			emit2(Op::Load, inst.type.kind(), Operand::make_reg(d), Operand::make_frame(out_->eh.slot));
		else
			emit1(Op::LoadException, inst.type.kind(), Operand::make_reg(d));
		finish_result(inst, d);
		break;
	}
	case Opcode::ExceptionSelector:
	{
		const Reg d = result_reg(inst);
		if (eh_model_ == EhModel::Host)
			emit2(Op::Load, inst.type.kind(), Operand::make_reg(d), Operand::make_frame(out_->eh.slot + 8));
		else
			emit1(Op::LoadSelector, inst.type.kind(), Operand::make_reg(d));
		finish_result(inst, d);
		break;
	}
	case Opcode::EhTry:
	case Opcode::EhCleanup:
	case Opcode::EhEnd:
	case Opcode::EhCatch:
	case Opcode::EhFilter:
	case Opcode::EhCatchAll:
		emit_eh(id);
		break;
	default:
		emit_terminator(id);
		break;
	}
	written_ |= clobber_[id] | early_[id];
	release_dying(position_);
	retire_dying();
}

// ---------------------------------------------------------------------------
// Copies, addresses, loads and stores

void FunctionSelector::emit_copy(const Instruction& inst)
{
	const TempInfo& t = temps_[inst.result];
	const TypeKind kind = inst.type.kind();
	if (t.cls == VClass::Memory)
	{
		const Value src = resolve(inst.ops[0]);
		const Operand from = memory_value_operand(src, inst.type);
		if (inst.type.is_object() && from.kind != OperandKind::Mem && from.kind != OperandKind::Reg)
			throw BackendError("object copy requires a storage operand");
		store_result_memory(inst, from, kind);
		return;
	}
	const Operand src = rm_operand(inst.ops[0], type_of(inst.ops[0]), select_scratch_);
	if (t.cls == VClass::Xmm)
	{
		if (src.kind == OperandKind::Symbol)
			throw BackendError("floating copy requires a numeric value or storage operand");
		const Reg d = result_reg(inst, dying_reg(inst.ops[0]));
		if (src.kind == OperandKind::Imm && !inst.type.is_vector())
		{
			// An integer carrier is copied by representation, not converted.
			load_into(select_scratch_, src, TypeKind::I64);
			emit2(Op::FMov, kind, Operand::make_reg(d), Operand::make_reg(select_scratch_));
		}
		else if (t.flags & TF_MAGNITUDE)
			emit2(Op::FAbs, kind, Operand::make_reg(d), src);
		else
			load_into(d, src, kind);
		finish_result(inst, d);
		return;
	}
	const Reg d = result_reg(inst, dying_reg(inst.ops[0]));
	if (src.kind == OperandKind::Mem)
	{
		// A typed load of the low bytes yields the normalized value.
		emit2(Op::Load, kind == TypeKind::Ptr ? TypeKind::Ptr : kind, Operand::make_reg(d), src);
	}
	else
	{
		// A raw copy from an XMM register keeps the source width for movd/movq.
		const TypeKind source_kind = src.kind == OperandKind::Reg && is_xmm(src.reg) ? type_of(inst.ops[0]).kind()
																					 : TypeKind::I64;
		load_into(d, src, source_kind);
		normalize_result(inst, d, kind);
	}
	finish_result(inst, d);
}

void FunctionSelector::emit_addr(const Instruction& inst)
{
	const TempInfo& t = temps_[inst.result];
	AddrExpr expr;
	if (t.addr != kNoId)
		expr = addrs_[t.addr];
	else if (!address_expr(body_->temps[inst.result].def, expr))
		throw InternalError("unsupported address");
	const Reg d = result_reg(inst);
	materialize_address(d, expr, true);
	finish_result(inst, d);
}

void FunctionSelector::emit_index(const Instruction& inst)
{
	const TempInfo& t = temps_[inst.result];
	if (t.addr != kNoId)
	{
		const AddrExpr expr = addrs_[t.addr];
		// (An address forms in any register at one cost: where it is wanted
		// -- a phi's register, a call's -- before a dying part's.)
		const Reg wanted = level_ >= 1 ? t.hint : kNoReg;
		const Reg base = dying_reg(inst.ops[0]);
		const Reg d = wanted != kNoReg ? result_reg(inst, wanted, base)
									   : result_reg(inst, base, dying_reg(inst.ops[1]));
		materialize_address(d, expr, true);
		finish_result(inst, d);
		return;
	}
	// base + offset * size with a size outside {1,2,4,8} or a symbol base
	// and register offset.
	const uint32_t size = value_bytes(inst.type);
	const Operand base = rm_operand(inst.ops[0], Type::scalar(TypeKind::Ptr), select_scratch_);
	const Operand off = rm_operand(inst.ops[1], type_of(inst.ops[1]), emit_scratch_);
	const Reg d = result_reg(inst, dying_reg(inst.ops[1]), kNoReg, mem_regs(base));
	// A homed offset is read at its own type, extending.
	const Value offset = resolve(inst.ops[1]);
	load_into(d, off,
		off.kind == OperandKind::Mem && offset.kind == ValueKind::Temp ? body_->temps[offset.index].type.kind()
																	   : TypeKind::I64);
	// value_bytes bounds element sizes below 2^31: an imm32 multiplier.
	if (size != 1)
		emit2(Op::Imul, TypeKind::I64, Operand::make_reg(d), Operand::make_imm(size));
	if (const int32_t shift = index_shift(inst))
		emit2(Op::Add, TypeKind::I64, Operand::make_reg(d), Operand::make_imm(static_cast<int64_t>(shift) * size));
	if (base.kind == OperandKind::Symbol)
	{
		// The symbol's address forms in the scratch register the result
		// (spilled to r10) does not occupy.
		const Reg s = d == select_scratch_ ? emit_scratch_ : select_scratch_;
		emit2(Op::Mov, TypeKind::Void, Operand::make_reg(s), base);
		emit2(Op::Add, TypeKind::I64, Operand::make_reg(d), Operand::make_reg(s));
	}
	else
		emit2(Op::Add, TypeKind::I64, Operand::make_reg(d), base);
	finish_result(inst, d);
}

void FunctionSelector::emit_load(const Instruction& inst)
{
	const TempInfo& t = temps_[inst.result];
	const TypeKind kind = inst.type.kind();
	const Operand mem = address_operand(inst.ops[0], select_scratch_);
	if (t.cls == VClass::Memory)
	{
		if (i386_pair(inst.type) && mem.reg == kFrame && mem.index == kNoReg)
		{
			const Value address = resolve(inst.ops[0]);
			const uint32_t id = address.is(ValueKind::Temp) ? temps_[address.index].addr : kNoId;
			if (id != kNoId && addrs_[id].kind == AddrExpr::Frame &&
				body_->slots[addrs_[id].base].kind == lowir::SlotKind::Wide)
			{
				// A composed pair owns its fresh slot. The load can
				// retain those two words where the legalizer put them.
				temps_[inst.result].home = mem.disp;
				return;
			}
		}
		store_result_memory(inst, mem, kind);
		return;
	}
	// The result takes its hinted register, else a dying address register.
	Reg prefer = kNoReg;
	if (t.hint == kNoReg && mem.reg != kNoReg && mem.reg < 16 && owner_[mem.reg] != kNoId && dies_here(owner_[mem.reg]))
		prefer = mem.reg;
	const Reg d = result_reg(inst, prefer);
	Inst& mir = emit2(t.cls == VClass::Xmm ? Op::FMov : Op::Load, kind, Operand::make_reg(d), mem);
	if (inst.flags & lowir::IF_VOLATILE)
		mir.flags |= MF_VOLATILE;
	finish_result(inst, d);
}

void FunctionSelector::emit_store(const Instruction& inst)
{
	const Type type = inst.type;
	const TypeKind kind = type.kind();
	const Value value = resolve(inst.ops[0]);
	if (value.kind == ValueKind::Temp && type.is_float() && body_->temps[value.index].type.is_float() &&
		body_->temps[value.index].type.kind() != kind)
	{
		// A floating store of another floating width converts implicitly.
		const TypeKind from = body_->temps[value.index].type.kind();
		const Operand src = temp_location(value.index);
		const Operand mem = address_operand(inst.ops[1], select_scratch_);
		const ConvKind conv = lowir::float_rank(kind) > lowir::float_rank(from) ? ConvKind::FPExt : ConvKind::FPTrunc;
		needs_scratch_area_ = true;
		if (kind == TypeKind::F80)
		{
			Inst& mir = emit2(Op::Convert, from, mem, src);
			mir.type2 = kind;
			mir.sub = static_cast<uint8_t>(conv);
			return;
		}
		const Reg x = static_cast<Reg>(XMM0 + 14);
		Inst& mir = emit2(Op::Convert, from, Operand::make_reg(x), src);
		mir.type2 = kind;
		mir.sub = static_cast<uint8_t>(conv);
		emit2(Op::FMov, kind, mem, Operand::make_reg(x));
		return;
	}
	if (i386_pair(type))
	{
		const Operand src = memory_value_operand(value, type);
		const Operand mem = address_operand(inst.ops[1], select_scratch_);
		copy_i386_pair(mem, src);
		return;
	}
	if (kind == TypeKind::I128 && store_wide_parts(inst))
		return;
	if (kind == TypeKind::F80 || kind == TypeKind::I128 || type.is_object())
	{
		const Operand src = memory_value_operand(value, type);
		if (type.is_object() && src.kind != OperandKind::Mem && src.kind != OperandKind::Reg)
			throw BackendError("object store requires a storage operand");
		const Operand mem = address_operand(inst.ops[1], select_scratch_);
		if (kind == TypeKind::F80)
			emit2(Op::FMov, kind, mem, src);
		else if (kind == TypeKind::I128)
		{
			Inst& mir = emit2(Op::Wide, kind, mem, src);
			mir.sub = static_cast<uint8_t>(WideOp::Move);
		}
		else
		{
			Inst& mir = emit2(Op::CopyBytes, TypeKind::Void, mem, src);
			mir.aux = static_cast<uint32_t>(value_bytes(type));
			mir.aux2 = value_align(type);
		}
		return;
	}
	if (value.kind == ValueKind::Temp && (temps_[value.index].flags & TF_RMW))
	{
		// The operation on its folded load (find_rmw), in memory: through a
		// truncation, at the store's width.
		const Instruction* def = &body_->instructions[body_->temps[value.index].def];
		if (def->op == Opcode::Convert)
			def = &body_->instructions[body_->temps[resolve(def->ops[0]).index].def];
		const Instruction& op = *def;
		const Operand mem = address_operand(inst.ops[1], select_scratch_);
		Op mop = Op::Add;
		Operand x;
		if (op.op == Opcode::Index)
			x = Operand::make_imm(static_cast<int64_t>(literal(resolve(op.ops[1])).low * value_bytes(op.type)));
		else
		{
			static const Op ops[] = { Op::Add, Op::Sub, Op::Imul, Op::Imul, Op::Imul, Op::Imul, Op::Imul, Op::And,
				Op::Or, Op::Xor };
			mop = ops[op.sub];
			const Value a = resolve(op.ops[0]);
			const Value other = a.kind == ValueKind::Temp && (temps_[a.index].flags & (TF_FOLDED | TF_RMW))
				? resolve(op.ops[1])
				: a;
			x = rm_operand(other, type, emit_scratch_);
			if (x.kind == OperandKind::Mem || x.kind == OperandKind::Symbol)
			{
				load_into(emit_scratch_, x, kind == TypeKind::Ptr ? TypeKind::Ptr : kind);
				x = Operand::make_reg(emit_scratch_);
			}
		}
		emit2(mop, kind, mem, x);
		return;
	}
	Operand src = rm_operand(inst.ops[0], type, emit_scratch_);
	const Operand mem = address_operand(inst.ops[1], select_scratch_);
	// i1 has a byte carrier but only one value bit. An ordinary byte
	// reader of the storage must see 0/1 even when the stored value's
	// producer is wider. Immediates were normalized by imm_for already.
	if (kind == TypeKind::I1 && value.kind == ValueKind::Temp && body_->temps[value.index].type.kind() != TypeKind::I1)
	{
		load_into(emit_scratch_, src, TypeKind::I64);
		normalize(emit_scratch_, TypeKind::I1);
		src = Operand::make_reg(emit_scratch_);
	}
	if (type.is_vector())
		src = vector_register(inst.ops[0], static_cast<Reg>(XMM0 + 15));
	if (type.is_float() || type.is_vector())
	{
		Inst& mir = emit2(Op::FMov, kind, mem, src);
		if (inst.flags & lowir::IF_VOLATILE)
			mir.flags |= MF_VOLATILE;
		return;
	}
	if (src.kind == OperandKind::Mem || src.kind == OperandKind::Symbol)
	{
		load_into(emit_scratch_, src, kind == TypeKind::Ptr ? TypeKind::Ptr : kind);
		src = Operand::make_reg(emit_scratch_);
	}
	Inst& mir = emit2(Op::Store, kind, mem, src);
	if (inst.flags & lowir::IF_VOLATILE)
		mir.flags |= MF_VOLATILE;
}

// ---------------------------------------------------------------------------
// Arithmetic

void FunctionSelector::emit_unary(const Instruction& inst)
{
	const TypeKind kind = inst.type.kind();
	const UnaryOp op = static_cast<UnaryOp>(inst.sub);
	if (op == UnaryOp::IsConstant)
	{
		const Reg d = result_reg(inst);
		load_into(d, Operand::make_imm(inst.ops[0].is(ValueKind::Integer)), kind);
		finish_result(inst, d);
		return;
	}
	if (kind == TypeKind::I128)
	{
		emit_wide(inst);
		return;
	}
	const Operand a = rm_operand(inst.ops[0], inst.type, select_scratch_);
	if (inst.type.is_float())
	{
		if (op == UnaryOp::Sqrt)
		{
			// (The instruction keeps the destination's upper lanes, and so
			// waits for what last wrote them: the value goes to the
			// destination first.)
			const Reg d = result_reg(inst, dying_reg(inst.ops[0]));
			if (!(a.kind == OperandKind::Reg && a.reg == d))
				load_into(d, a, kind);
			Inst& mir = emit3(
				Op::Vector, TypeKind::V128, Operand::make_reg(d), Operand::make_reg(d), Operand::make_reg(d));
			mir.sub = static_cast<uint8_t>(kind == TypeKind::F64 ? lowir::VectorOp::Sqrtsd : lowir::VectorOp::Sqrtss);
			finish_result(inst, d);
			return;
		}
		if (op != UnaryOp::Neg)
			throw BackendError("unsupported floating unary operation");
		if (kind == TypeKind::F80)
		{
			Inst& mir = emit2(Op::FNeg, kind, memory_result(inst), a);
			(void)mir;
			return;
		}
		const Reg d = result_reg(inst, dying_reg(inst.ops[0]));
		emit2(Op::FNeg, kind, Operand::make_reg(d), a);
		finish_result(inst, d);
		return;
	}
	if (op == UnaryOp::Not)
	{
		Operand lhs = a;
		if (lhs.kind == OperandKind::Imm)
		{
			load_into(select_scratch_, lhs, TypeKind::I64);
			lhs = Operand::make_reg(select_scratch_);
		}
		const Reg d = result_reg(inst);
		emit2(Op::Cmp, kind, lhs, Operand::make_imm(0));
		Inst& set = emit1(Op::Setcc, TypeKind::Void, Operand::make_reg(d));
		set.sub = CC_E;
		emit2(Op::Movzx, TypeKind::Void, Operand::make_reg(d), Operand::make_reg(d));
		finish_result(inst, d);
		return;
	}
	if (op == UnaryOp::CountOnes)
	{
		const Reg d = result_reg(inst, dying_reg(inst.ops[0]));
		Operand src = a;
		if (src.kind == OperandKind::Imm)
		{
			load_into(select_scratch_, src, kind);
			src = Operand::make_reg(select_scratch_);
		}
		emit2(Op::Popcnt, kind, Operand::make_reg(d), src);
		finish_result(inst, d);
		return;
	}
	if (op == UnaryOp::CountTrailingZeros || op == UnaryOp::CountLeadingZeros)
	{
		// bsf, or bsr and 31 - index (63 - index) as index ^ 31 (^ 63):
		// either is small and non-negative, normalized at the result's width.
		const Reg d = result_reg(inst, dying_reg(inst.ops[0]));
		Operand src = a;
		if (src.kind == OperandKind::Imm)
		{
			load_into(select_scratch_, src, kind);
			src = Operand::make_reg(select_scratch_);
		}
		emit2(op == UnaryOp::CountTrailingZeros ? Op::Bsf : Op::Bsr, kind, Operand::make_reg(d), src);
		if (op == UnaryOp::CountLeadingZeros)
			emit2(Op::Xor, TypeKind::I64, Operand::make_reg(d), Operand::make_imm(register_bytes(kind) == 8 ? 63 : 31));
		finish_result(inst, d);
		return;
	}
	const Reg d = result_reg(inst, dying_reg(inst.ops[0]));
	load_into(d, a, kind == TypeKind::Ptr ? TypeKind::Ptr : kind);
	if (op == UnaryOp::Neg)
	{
		emit1(Op::Neg, TypeKind::Void, Operand::make_reg(d));
		normalize_result(inst, d, kind);
	}
	else if (op == UnaryOp::BitNot)
	{
		emit1(Op::Not, TypeKind::Void, Operand::make_reg(d));
		if (!signed_integer(kind))
			normalize_result(inst, d, kind);
	}
	else
	{
		emit1(Op::Bswap, kind, Operand::make_reg(d));
		normalize_result(inst, d, kind);
	}
	finish_result(inst, d);
}

void FunctionSelector::emit_binary(const Instruction& inst)
{
	const TypeKind kind = inst.type.kind();
	const BinaryOp op = static_cast<BinaryOp>(inst.sub);
	if (inst.type.is_float())
	{
		emit_float_binary(inst);
		return;
	}
	if (kind == TypeKind::I128)
	{
		emit_wide(inst);
		return;
	}
	if (op == BinaryOp::Div || op == BinaryOp::Mod || op == BinaryOp::UDiv || op == BinaryOp::UMod)
	{
		emit_divide(inst);
		return;
	}
	if (op == BinaryOp::Shl || op == BinaryOp::Shr || op == BinaryOp::UShr)
	{
		emit_shift(inst);
		return;
	}
	if (level_ >= 1 && rotate_[inst.result] != 0)
	{
		if (rotate_[inst.result] >= 254)
		{
			const bool rol = rotate_[inst.result] == 255;
			const Instruction& first = body_->instructions[body_->temps[resolve(inst.ops[0]).index].def];
			const Instruction& second = body_->instructions[body_->temps[resolve(inst.ops[1]).index].def];
			const Instruction& shift = (static_cast<BinaryOp>(first.sub) == BinaryOp::Shl) == rol ? first : second;
			const Value x = resolve(shift.ops[0]);
			const Operand a = rm_operand(x, inst.type, select_scratch_);
			const Operand c = rm_operand(shift.ops[1], type_of(shift.ops[1]), emit_scratch_);
			load_into(RCX, c, TypeKind::I64);
			const Reg d = result_reg(inst, dying_reg(x), kNoReg, 1u << RCX);
			if (a.kind == OperandKind::Mem)
				emit2(Op::Load, kind, Operand::make_reg(d), a);
			else
				load_into(d, a, TypeKind::I64);
			emit2(rol ? Op::Rol : Op::Ror, TypeKind::I64, Operand::make_reg(d), Operand::make_reg(RCX));
			finish_result(inst, d);
			return;
		}
		// A rotation (find_rmw): x, the value both shifts read, into the
		// result's register, then rol by the left shift's count, or ror by
		// the right one's when it is the smaller.
		const unsigned width = static_cast<unsigned>(value_bytes(inst.type) * 8);
		const unsigned left = rotate_[inst.result];
		const Value x = resolve(body_->instructions[body_->temps[resolve(inst.ops[0]).index].def].ops[0]);
		const Operand a = rm_operand(x, inst.type, select_scratch_);
		const Reg d = result_reg(inst, dying_reg(x));
		if (a.kind == OperandKind::Mem)
			emit2(Op::Load, kind, Operand::make_reg(d), a);
		else
			load_into(d, a, TypeKind::I64);
		const bool rol = left * 2 <= width;
		emit2(rol ? Op::Rol : Op::Ror, kind == TypeKind::U32 ? TypeKind::U32 : TypeKind::I64, Operand::make_reg(d),
			Operand::make_imm(rol ? left : width - left));
		finish_result(inst, d);
		return;
	}

	if (level_ >= 1 && op == BinaryOp::And)
	{
		Value source = resolve(inst.ops[0]), mask = resolve(inst.ops[1]);
		if (source.kind == ValueKind::Integer)
			std::swap(source, mask);
		if (mask.kind == ValueKind::Integer && source.kind == ValueKind::Temp &&
			source.index >= body_->parameter_count && body_->temps[source.index].def != kNoId)
		{
			const lowir::Literal bits = literal(mask);
			const unsigned bytes = bits.high == 0 ? (bits.low == 0xff                ? 1
															: bits.low == 0xffff     ? 2
															: bits.low == 0xffffffff ? 4
																					 : 0)
												  : 0;
			const bool normalized = kind == TypeKind::I64 || kind == TypeKind::U32 ||
				(kind == TypeKind::I32 && bytes < 4);
			const Instruction& producer = body_->instructions[body_->temps[source.index].def];
			if (producer.op == Opcode::Convert && (temps_[source.index].flags & TF_FOLDED))
				source = resolve(producer.ops[0]);
			if (source.kind != ValueKind::Temp || source.index < body_->parameter_count ||
				body_->temps[source.index].def == kNoId)
				throw InternalError("folded mask source is not an integer load");
			const Instruction& load = body_->instructions[body_->temps[source.index].def];
			if (bytes != 0 && normalized && load.op == Opcode::Load && load.type.is_integer() &&
				load.type.kind() != TypeKind::I1 && !(load.flags & lowir::IF_VOLATILE) &&
				register_bytes(load.type.kind()) >= bytes && temps_[source.index].uses == 1 &&
				(temps_[source.index].flags & TF_FOLDED))
			{
				const Operand address = address_operand(load.ops[0], select_scratch_);
				const Reg d = result_reg(inst, kNoReg, kNoReg, mem_regs(address));
				emit2(Op::Load,
					bytes == 1       ? TypeKind::U8
						: bytes == 2 ? TypeKind::U16
									 : TypeKind::U32,
					Operand::make_reg(d), address);
				finish_result(inst, d);
				return;
			}
		}
	}
	const bool commutative = op != BinaryOp::Sub;
	const bool wide_mem = kind == TypeKind::I64 || kind == TypeKind::Ptr || kind == TypeKind::I32 ||
		kind == TypeKind::U32;
	Operand a = rm_operand(inst.ops[0], inst.type, select_scratch_);
	Operand b = rm_operand(inst.ops[1], inst.type, emit_scratch_);
	// A scaled byte offset holds x * K / scale (find_scaled_offsets).
	if (op == BinaryOp::Mul && level_ >= 1 && scale_of_[inst.result] != 0)
	{
		if (a.kind == OperandKind::Imm)
			std::swap(a, b);
		b = Operand::make_imm(b.imm / scale_of_[inst.result]);
	}
	if (b.kind == OperandKind::Symbol)
	{
		load_into(emit_scratch_, b, TypeKind::Ptr);
		b = Operand::make_reg(emit_scratch_);
	}
	if (a.kind == OperandKind::Symbol)
	{
		load_into(select_scratch_, a, TypeKind::Ptr);
		a = Operand::make_reg(select_scratch_);
	}
	// Put an imm64 directly in the product's register when its other
	// operand is memory. Keep the address intact until IMUL reads it.
	if (level_ >= 1 && op == BinaryOp::Mul && kind == TypeKind::I64 &&
		((a.kind == OperandKind::Mem && b.kind == OperandKind::Imm && !fits_imm32(b)) ||
			(b.kind == OperandKind::Mem && a.kind == OperandKind::Imm && !fits_imm32(a))))
	{
		const Operand memory = a.kind == OperandKind::Mem ? a : b;
		const Operand factor = a.kind == OperandKind::Imm ? a : b;
		const Reg planned = temps_[inst.result].greg;
		if (planned == kNoReg || !memory.uses_reg(planned))
		{
			const Reg d = result_reg(inst, kNoReg, kNoReg, mem_regs(memory));
			load_into(d, factor, TypeKind::I64);
			emit2(Op::Imul, TypeKind::I64, Operand::make_reg(d), memory);
			finish_result(inst, d);
			return;
		}
	}
	// A narrow memory right operand and a multiplier beyond imm32 go to a
	// register: r11, or r10 when the left operand (after a swap, the former
	// right operand) already occupies r11.
	auto right_to_register = [&]() {
		// O1+: a 32-bit multiply reads its multiplier's low 32 bits only, so
		// one beyond imm32 as an i64 (a u32 hash constant above 2^31) is its
		// sign-extended low half, an imm32 (imul r32, r/m32, imm32).
		if (level_ >= 1 && op == BinaryOp::Mul && b.kind == OperandKind::Imm && !fits_imm32(b) &&
			(kind == TypeKind::U32 || kind == TypeKind::I32))
			b = Operand::make_imm(static_cast<int32_t>(static_cast<uint32_t>(b.imm)));
		const bool load = (b.kind == OperandKind::Mem && !wide_mem) ||
			(op == BinaryOp::Mul && b.kind == OperandKind::Imm && !fits_imm32(b));
		if (!load)
			return;
		const Reg s = a.uses_reg(emit_scratch_) ? select_scratch_ : emit_scratch_;
		load_into(s, b, b.kind == OperandKind::Mem ? kind : TypeKind::I64);
		b = Operand::make_reg(s);
	};
	right_to_register();
	// A commutative operation with only its left operand in memory or
	// immediate swaps so the register operand is the destination source.
	if (commutative && a.kind != OperandKind::Reg && b.kind == OperandKind::Reg)
	{
		std::swap(a, b);
		right_to_register();
	}
	// A dying operand's register can take the result.
	auto reusable = [&](const Operand& op) {
		return op.kind == OperandKind::Reg && op.reg < 16 && owner_[op.reg] != kNoId && dies_here(owner_[op.reg]);
	};
	const Reg dying_a = reusable(a) ? a.reg : kNoReg;
	const Reg dying_b = commutative && reusable(b) ? b.reg : kNoReg;
	uint32_t exclude = mem_regs(b);
	if (dying_b != kNoReg)
		exclude &= ~(1u << dying_b);

	// A result without a register goes to r11 when the right operand (the
	// former left one, after a swap) reads r10.
	const Reg d = result_reg(inst, dying_a, dying_b, exclude);
	static const Op ops[] = { Op::Add, Op::Sub, Op::Imul, Op::Imul, Op::Imul, Op::Imul, Op::Imul, Op::And, Op::Or,
		Op::Xor };
	const Op mop = ops[static_cast<unsigned>(op)];
	const Operand dst = Operand::make_reg(d);
	const bool bitwise = op == BinaryOp::And || op == BinaryOp::Or || op == BinaryOp::Xor;
	// A 32-bit unsigned operation zero-extends its wrapping result itself.
	// Baseline signed arithmetic uses its own width and extends when a
	// reader needs it. O1+ can instead keep a canonical 64-bit nowrap
	// result for its readers and their tests (find_low_reads).
	const bool word =
		(!bitwise || (level_ >= 1 && (kind == TypeKind::U32 || (kind == TypeKind::I32 && low_read(inst.result))))) &&
		(kind == TypeKind::U32 || (kind == TypeKind::I32 && (level_ < 1 || low_read(inst.result))));
	// Two Booleans every reader of which reads the byte join in their bytes
	// (find_byte_booleans): their compares wrote no more.
	const bool bytes = level_ >= 1 && bitwise && byte_only_[inst.result];
	const TypeKind width = bytes ? TypeKind::U8 : b.kind == OperandKind::Mem || word ? kind : TypeKind::I64;
	if (a.kind == OperandKind::Reg && a.reg == d)
		emit2(mop, width, dst, b);
	else if (commutative && b.kind == OperandKind::Reg && b.reg == d)
		emit2(mop, width, dst, a);
	else
	{
		// IMUL's immediate form reads a distinct source before writing d.
		// Preserve the existing LEA/shift choices for their cheap factors.
		bool independent = level_ >= 1 && mop == Op::Imul && b.kind == OperandKind::Imm && fits_imm32(b) &&
			(a.kind == OperandKind::Reg || (a.kind == OperandKind::Mem && width == kind));
		if (independent)
		{
			int64_t odd = b.imm > 0 ? b.imm : 0;
			while (odd != 0 && (odd & 1) == 0)
				odd >>= 1;
			independent = !((width == TypeKind::I64 && (odd == 1 || odd == 3 || odd == 5 || odd == 9)) ||
				((width == TypeKind::U32 || width == TypeKind::I32) && odd == 1));
		}
		if (independent)
			emit3(Op::Imul, width, dst, a, b);
		else
		{
			if (a.kind == OperandKind::Mem)
				emit2(Op::Load, kind == TypeKind::Ptr ? TypeKind::Ptr : kind, dst, a);
			else
				load_into(d, a, TypeKind::I64);
			emit2(mop, width, dst, b);
		}
	}
	// A result known to fit its type non-negatively (fits_; an unsigned one
	// below its width, which a wrapped result would claim), or one computed
	// at 64 bits from canonical operands that never wraps its type
	// (`nowrap`: signed source arithmetic, a bounded loop counter), is
	// already in its canonical form; a 32-bit form zero-extends instead.
	const bool no_wrap = level_ >= 1 && (inst.flags & lowir::IF_NO_WRAP) != 0 && width == TypeKind::I64;
	if (narrow_integer(kind) && !fits_unnormalized_bits(fits_[inst.result], kind) && !no_wrap)
	{
		if (width != TypeKind::I64)
		{
			if (kind == TypeKind::I32)
				normalize_result(inst, d, kind);
		}
		else if (!bitwise)
			normalize_result(inst, d, kind);
	}
	finish_result(inst, d);
}

void FunctionSelector::emit_float_binary(const Instruction& inst)
{
	const TypeKind kind = inst.type.kind();
	static const Op ops[] = { Op::FAdd, Op::FSub, Op::FMul, Op::FDiv };
	const unsigned sub = inst.sub;
	if (sub > static_cast<unsigned>(BinaryOp::Div))
		throw BackendError("unsupported floating binary operation");
	const Operand a = rm_operand(inst.ops[0], inst.type, select_scratch_);
	const Operand b = rm_operand(inst.ops[1], inst.type, emit_scratch_);
	if (kind == TypeKind::F80)
	{
		emit3(ops[sub], kind, memory_result(inst), a, b);
		return;
	}
	// Add and multiply commute. A subtraction or division reads its second
	// operand after the copy of the first, so the result takes another
	// register.
	const bool commutes = sub == 0 || sub == 2;
	const uint32_t second = !commutes && b.kind == OperandKind::Reg ? 1u << b.reg : 0;
	const Reg d = result_reg(inst, dying_reg(inst.ops[0]), commutes ? dying_reg(inst.ops[1]) : kNoReg, second);
	emit3(ops[sub], kind, Operand::make_reg(d), a, b);
	finish_result(inst, d);
}

// The nonzero count makes a 32-bit write, even when the input register
// contains unspecified ABI upper bits. All reads use only the low word.
bool FunctionSelector::word_shift(const Instruction& inst) const
{
	if (level_ < 1 || inst.op != Opcode::Binary)
		return false;
	const TypeKind kind = inst.type.kind();
	const BinaryOp op = static_cast<BinaryOp>(inst.sub);
	if ((kind != TypeKind::U32 && kind != TypeKind::I32) ||
		(op != BinaryOp::Shr && op != BinaryOp::UShr && !(op == BinaryOp::Shl && kind == TypeKind::U32)))
		return false;
	const Value count = resolve(inst.ops[1]);
	return count.kind == ValueKind::Integer && literal(count).high == 0 && literal(count).low > 0 &&
		literal(count).low < 32;
}

void FunctionSelector::emit_shift(const Instruction& inst)
{
	const TypeKind kind = inst.type.kind();
	const BinaryOp op = static_cast<BinaryOp>(inst.sub);
	const Operand a = rm_operand(inst.ops[0], inst.type, select_scratch_);
	const Value cv = resolve(inst.ops[1]);
	Operand count;
	if (cv.kind == ValueKind::Integer)
	{
		count = Operand::make_imm(static_cast<int64_t>(literal(cv).low & 63));
		// A scaled byte offset holds x << (k - log2 scale) (find_scaled_offsets).
		if (op == BinaryOp::Shl && level_ >= 1 && scale_of_[inst.result] != 0)
			count.imm -= log2_of(scale_of_[inst.result]);
	}
	else
	{
		const Operand c = rm_operand(inst.ops[1], type_of(inst.ops[1]), emit_scratch_);
		load_into(RCX, c, TypeKind::I64);
		count = Operand::make_reg(RCX);
	}
	// (A count in rcx keeps the result out of it.)
	const Reg d = result_reg(inst, dying_reg(inst.ops[0]), kNoReg, count.kind == OperandKind::Imm ? 0u : 1u << RCX);
	const bool word = word_shift(inst);
	if (a.kind == OperandKind::Mem)
		emit2(Op::Load, word ? TypeKind::U32 : kind == TypeKind::Ptr ? TypeKind::Ptr : kind, Operand::make_reg(d), a);
	else if (word && a.kind == OperandKind::Reg && a.reg != d)
		emit2(Op::Zext, TypeKind::U32, Operand::make_reg(d), a);
	else
		load_into(d, a, TypeKind::I64);
	const Operand dst = Operand::make_reg(d);
	if (word)
	{
		emit2(op == BinaryOp::Shl ? Op::Shl : op == BinaryOp::UShr ? Op::Shr : Op::Sar, TypeKind::U32, dst, count);
		if (kind == TypeKind::I32 && op == BinaryOp::Shr)
			normalize_result(inst, d, kind);
		finish_result(inst, d);
		return;
	}
	// O1+: a u32 shift left or arithmetic right by an immediate below 32
	// in its 32-bit form, which zero-extends.
	const bool short_u32 = level_ >= 1 && kind == TypeKind::U32 && count.kind == OperandKind::Imm && count.imm < 32;
	if (short_u32 && op != BinaryOp::UShr)
		emit2(op == BinaryOp::Shl ? Op::Shl : Op::Sar, TypeKind::U32, dst, count);
	else if (op == BinaryOp::Shl)
	{
		emit2(Op::Shl, TypeKind::I64, dst, count);
		if (!fits_unnormalized_bits(fits_[inst.result], kind))
			normalize_result(inst, d, kind);
	}
	else if (op == BinaryOp::UShr)
	{
		if (signed_integer(kind) && kind != TypeKind::I64)
			normalize(d, unsigned_of(kind));
		emit2(Op::Shr, TypeKind::I64, dst, count);
		if (signed_integer(kind) && kind != TypeKind::I64)
			normalize_result(inst, d, kind);
	}
	else
	{
		const bool unsigned_kind = narrow_integer(kind) && !signed_integer(kind);
		if (unsigned_kind)
			normalize(d, signed_of(kind));
		emit2(Op::Sar, TypeKind::I64, dst, count);
		if (unsigned_kind)
			normalize_result(inst, d, kind);
	}
	finish_result(inst, d);
}

void FunctionSelector::emit_compare(const Instruction& inst)
{
	const Type type = inst.type;
	const TypeKind kind = type.kind();
	ComparePredicate pred = static_cast<ComparePredicate>(inst.sub);
	// A compare with zero of a tested `x & y` (find_folds): the test sets the
	// flags and the result takes its condition.
	const Value conj = resolve(inst.ops[0]);
	const bool tested = conj.kind == ValueKind::Temp && (temps_[conj.index].flags & TF_TESTED) != 0;
	Operand a = tested ? Operand::make_reg(select_scratch_) : rm_operand(inst.ops[0], type, select_scratch_);
	Operand b = tested ? Operand::make_imm(0) : rm_operand(inst.ops[1], type, emit_scratch_);
	if (kind == TypeKind::I128)
	{
		const Reg d = result_reg(inst);
		Inst& mir = emit3(Op::WideSetcc, kind, Operand::make_reg(d), a, b);
		mir.sub = static_cast<uint8_t>(pred);
		finish_result(inst, d);
		return;
	}
	if (type.is_float())
	{
		const Reg d = result_reg(inst);
		Inst& mir = emit3(Op::FSetcc, kind, Operand::make_reg(d), a, b);
		mir.sub = static_cast<uint8_t>(pred);
		if (inst.op == Opcode::FenvCompareSignal)
			mir.flags |= MF_SIGNALING_COMPARE;
		finish_result(inst, d);
		return;
	}
	if (b.kind == OperandKind::Symbol)
	{
		load_into(emit_scratch_, b, TypeKind::Ptr);
		b = Operand::make_reg(emit_scratch_);
	}
	if (a.kind == OperandKind::Symbol)
	{
		load_into(select_scratch_, a, TypeKind::Ptr);
		a = Operand::make_reg(select_scratch_);
	}
	if (a.kind == OperandKind::Imm && b.kind != OperandKind::Imm)
	{
		std::swap(a, b);
		pred = swapped(pred);
	}
	if (a.kind == OperandKind::Imm || (a.kind == OperandKind::Mem && b.kind == OperandKind::Mem))
	{
		load_into(select_scratch_, a, kind == TypeKind::Ptr ? TypeKind::Ptr : kind);
		a = Operand::make_reg(select_scratch_);
	}
	const TempInfo& t = temps_[inst.result];
	const Instruction* user = t.uses == 1 && t.user != kNoId ? &body_->instructions[t.user] : nullptr;
	const bool byte_return = level_ == 0 && user != nullptr && user->op == Opcode::Return &&
		register_bytes(user->type.kind()) == 1 && resolve(user->ops[0]) == Value::temp(inst.result) &&
		inst_block_[t.user] == block_ && pos_[t.user] == position_ + 1;
	const Reg d = tested ? result_reg(inst)
						 : result_reg(inst, byte_return ? RAX : dying_reg(inst.ops[0]),
							   byte_return ? dying_reg(inst.ops[0]) : dying_reg(inst.ops[1]));
	Cond cond = int_cond(pred);
	if (tested)
		cond = emit_and_test(body_->instructions[body_->temps[conj.index].def], pred == ComparePredicate::Ne);
	else
		emit2(Op::Cmp, compare_width(inst, a), a, b);
	Inst& set = emit1(Op::Setcc, TypeKind::Void, Operand::make_reg(d));
	set.sub = cond;
	// O1+: a result whose one reader stores its byte needs no extension.
	const bool byte_stored = level_ >= 1 && user != nullptr && user->op == Opcode::Store &&
		register_bytes(user->type.kind()) == 1 && resolve(user->ops[0]) == Value::temp(inst.result) &&
		!(resolve(user->ops[1]) == Value::temp(inst.result)) && !(t.flags & (TF_GLOBAL | TF_HOMED)) &&
		d != select_scratch_ && d != emit_scratch_;
	// SETcc defines every bit of the Boolean byte an ABI return observes.
	// A spilled or shared carrier retains the usual full-register value.
	const bool returned = byte_return && !(t.flags & (TF_GLOBAL | TF_HOMED)) && d != select_scratch_ &&
		d != emit_scratch_;
	if (!returned && !byte_stored && !(level_ >= 1 && byte_only_[inst.result]))
		emit2(Op::Movzx, TypeKind::Void, Operand::make_reg(d), Operand::make_reg(d));
	finish_result(inst, d);
}

// cmov<cc> d, t over d = f, on the condition's flags: a compare fused into
// the select or a test of the condition (a Boolean's byte,
// find_byte_booleans), set first, as d may take a dying operand's
// register. The moves past the flags keep them (the emitter zeroes by mov
// there). t goes to a register (r11 unless in its own); d holding t's
// dying register instead takes f under the inverted condition.
// What `add` adds to `base`: 1 or -1, else 0.
int FunctionSelector::count_step(const Instruction& add, Value base) const
{
	const lowir::BinaryOp op = static_cast<lowir::BinaryOp>(add.sub);
	if ((op != lowir::BinaryOp::Add && op != lowir::BinaryOp::Sub) || !(resolve(add.ops[0]) == base))
		return 0;
	const Value by = resolve(add.ops[1]);
	if (by.kind != ValueKind::Integer || literal(by).high != 0 || literal(by).low != 1)
		return 0;
	return op == lowir::BinaryOp::Add ? 1 : -1;
}

// A select whose arm is absorb_count's step, the compare's flags set: the
// carry flag decides most of them, adding or taking away itself. Unordered
// floating operands set it, as `ucomisd` reports them (`ae` is an ordered
// test, `b` an unordered one).
void FunctionSelector::emit_count(const Instruction& inst, Cond cc)
{
	const unsigned at = (temps_[resolve(inst.ops[1]).index].flags & TF_FUSED) != 0 ? 1 : 2;
	const Value base = resolve(inst.ops[3 - at]);
	const int step = count_step(body_->instructions[body_->temps[resolve(inst.ops[at]).index].def], base);
	const Cond when = at == 1 ? cc : invert(cc);
	const TypeKind kind = inst.type.kind();
	const Reg d = result_reg(inst, dying_reg(base), kNoReg, 0);
	const Operand from = rm_operand(base, inst.type, d);
	if (from.kind == OperandKind::Mem)
		emit2(Op::Load, kind, Operand::make_reg(d), from);
	else
		load_into(d, from, TypeKind::I64);
	if (when == CC_B)
		emit2(step > 0 ? Op::Adc : Op::Sbb, kind, Operand::make_reg(d), Operand::make_imm(0));
	else if (when == CC_AE)
		emit2(step > 0 ? Op::Sbb : Op::Adc, kind, Operand::make_reg(d), Operand::make_imm(-1, -1));
	else
	{
		emit2(Op::Lea, kind, Operand::make_reg(emit_scratch_), Operand::make_mem(d, step));
		Inst& mov = emit2(Op::Cmov, TypeKind::Void, Operand::make_reg(d), Operand::make_reg(emit_scratch_));
		mov.sub = when;
	}
	normalize_result(inst, d, kind);
	finish_result(inst, d);
}

// The flags of a select's condition: a compare fused into the select, a
// test of the condition, or its truth. `known` when the condition is a
// literal (no flags are set), `taken` its truth then.
Cond FunctionSelector::select_condition(Value cond, bool& known, bool& taken)
{
	Cond cc = CC_NE;
	known = cond.kind == ValueKind::Integer;
	taken = known && (literal(cond).low | literal(cond).high) != 0;
	if (cond.kind == ValueKind::Temp && (temps_[cond.index].flags & TF_FUSED))
		cc = compare_flags(body_->instructions[body_->temps[cond.index].def]);
	else if (cond.kind == ValueKind::Temp && (temps_[cond.index].flags & TF_TESTED))
		cc = emit_and_test(body_->instructions[body_->temps[cond.index].def], true);
	else if (!known)
	{
		const Type type = type_of(cond);
		if (!(type.is_integer() || type.is_pointer()) || type.kind() == TypeKind::I128)
			throw BackendError("unsupported select condition");
		const Operand c = rm_operand(cond, type, select_scratch_);
		known = c.kind != OperandKind::Reg && c.kind != OperandKind::Mem;
		taken = c.kind == OperandKind::Symbol || (c.kind == OperandKind::Imm && (c.imm | c.imm_high) != 0);
		const TypeKind width = cond.kind == ValueKind::Temp && known_boolean(cond.index) ? TypeKind::U8
			: type.is_pointer()                                                          ? TypeKind::Ptr
																						 : type.kind();
		if (c.kind == OperandKind::Reg)
			emit2(Op::Test, width, c, c);
		else if (c.kind == OperandKind::Mem)
			emit2(Op::Cmp, width, c, Operand::make_imm(0));
	}
	return cc;
}

// A choice between floating values. A fused compare of values as wide makes
// a lane mask over the bits in which the two values differ, which turn the
// second value into the first (lanes above the scalars are not read).
// Under any other condition the two values' bits go through the scratch
// registers and a cmov (moves between the register classes keep the flags).
void FunctionSelector::emit_float_select(const Instruction& inst)
{
	const Value cond = resolve(inst.ops[0]);
	Value t = resolve(inst.ops[1]), f = resolve(inst.ops[2]);
	const TypeKind kind = inst.type.kind();
	const bool wide = kind == TypeKind::F64;
	const TypeKind word = wide ? TypeKind::I64 : TypeKind::U32;
	const auto bits = [&](Operand from, Reg into, Reg lanes) {
		if (from.kind == OperandKind::Mem)
		{
			emit2(Op::Load, word, Operand::make_reg(into), from);
			return;
		}
		if (from.kind != OperandKind::Reg)
		{
			load_into(lanes, from, kind);
			from = Operand::make_reg(lanes);
		}
		emit2(Op::Vector, TypeKind::V128, Operand::make_reg(into), from).sub = static_cast<uint8_t>(
			wide ? lowir::VectorOp::Toi64 : lowir::VectorOp::Toi32);
	};
	const auto choose = [&](Cond cc) {
		Inst& mov = emit2(
			Op::Cmov, TypeKind::Void, Operand::make_reg(emit_scratch_), Operand::make_reg(select_scratch_));
		mov.sub = cc;
	};
	const auto finish_bits = [&](Reg d) {
		emit2(Op::Vector, TypeKind::V128, Operand::make_reg(d), Operand::make_reg(emit_scratch_)).sub =
			static_cast<uint8_t>(wide ? lowir::VectorOp::Fromi64 : lowir::VectorOp::Fromi32);
		finish_result(inst, d);
	};

	const Instruction* test = cond.kind == ValueKind::Temp && (temps_[cond.index].flags & TF_FUSED)
		? &body_->instructions[body_->temps[cond.index].def]
		: nullptr;
	// The lane compare's predicates: less (1), less or equal (2) and, true
	// of a NaN, not less (5) and not less or equal (6); the others swap
	// the operands.
	unsigned code = 0;
	bool swap = false;
	if (test != nullptr && test->op == Opcode::Compare && test->type == inst.type && !(t == f))
		switch (static_cast<lowir::ComparePredicate>(test->sub))
		{
		case lowir::ComparePredicate::Lt:
			code = 1;
			break;
		case lowir::ComparePredicate::Gt:
			code = 1;
			swap = true;
			break;
		case lowir::ComparePredicate::Le:
			code = 2;
			break;
		case lowir::ComparePredicate::Ge:
			code = 2;
			swap = true;
			break;
		case lowir::ComparePredicate::Uge:
			code = 5;
			break;
		case lowir::ComparePredicate::Ule:
			code = 5;
			swap = true;
			break;
		case lowir::ComparePredicate::Ugt:
			code = 6;
			break;
		case lowir::ComparePredicate::Ult:
			code = 6;
			swap = true;
			break;
		default:
			break;
		}
	if (code != 0)
	{
		load_into(kMaskLanes, rm_operand(test->ops[swap ? 1 : 0], inst.type, select_scratch_), kind);
		Operand y = rm_operand(test->ops[swap ? 0 : 1], inst.type, select_scratch_);
		if (y.kind != OperandKind::Reg)
		{
			load_into(kOtherLanes, y, kind);
			y = Operand::make_reg(kOtherLanes);
		}
		Inst& mask = emit3(Op::Vector, TypeKind::V128, Operand::make_reg(kMaskLanes), Operand::make_reg(kMaskLanes), y);
		mask.sub = static_cast<uint8_t>(wide ? lowir::VectorOp::Cmppd : lowir::VectorOp::Cmpps);
		mask.aux = code;
		Operand other = rm_operand(f, inst.type, select_scratch_);
		if (other.kind != OperandKind::Reg)
		{
			load_into(kOtherLanes, other, kind);
			other = Operand::make_reg(kOtherLanes);
		}
		const Reg d = result_reg(inst, dying_reg(t), kNoReg, 1u << other.reg);
		if (d == other.reg)
		{
			// An assigned result or the spill scratch may overlap the
			// false operand. Test the mask and select the scalar bits
			// before writing the overlapping register.
			const Operand scratch = Operand::make_reg(select_scratch_);
			emit2(Op::Vector, TypeKind::V128, scratch, Operand::make_reg(kMaskLanes)).sub = static_cast<uint8_t>(
				lowir::VectorOp::Toi32);
			emit2(Op::Test, TypeKind::U32, scratch, scratch);
			bits(other, emit_scratch_, kMaskLanes);
			bits(rm_operand(t, inst.type, select_scratch_), select_scratch_, kOtherLanes);
			choose(CC_NE);
			finish_bits(d);
			return;
		}
		load_into(d, rm_operand(t, inst.type, select_scratch_), kind);
		const auto lanes = [&](lowir::VectorOp op, const Operand& with) {
			emit3(Op::Vector, TypeKind::V128, Operand::make_reg(d), Operand::make_reg(d), with).sub =
				static_cast<uint8_t>(op);
		};
		lanes(lowir::VectorOp::Pxor, other);
		lanes(lowir::VectorOp::Pand, Operand::make_reg(kMaskLanes));
		lanes(lowir::VectorOp::Pxor, other);
		finish_result(inst, d);
		return;
	}
	bool known, taken;
	const Cond cc = select_condition(cond, known, taken);
	if (known)
		t = f = taken ? t : f;
	if (t == f)
	{
		const Reg d = result_reg(inst, dying_reg(t));
		load_into(d, rm_operand(t, inst.type, select_scratch_), kind);
		finish_result(inst, d);
		return;
	}
	// A literal's lanes are loaded through the first scratch register.
	// Move the other value's bits into that register last.
	bits(rm_operand(f, inst.type, emit_scratch_), emit_scratch_, kMaskLanes);
	bits(rm_operand(t, inst.type, select_scratch_), select_scratch_, kOtherLanes);
	choose(cc);
	finish_bits(result_reg(inst));
}

void FunctionSelector::emit_select(const Instruction& inst)
{
	if (inst.type.is_float())
	{
		emit_float_select(inst);
		return;
	}
	const Value cond = resolve(inst.ops[0]);
	Value t = resolve(inst.ops[1]), f = resolve(inst.ops[2]);
	const TypeKind kind = inst.type.is_pointer() ? TypeKind::Ptr : inst.type.kind();
	bool known, taken;
	const Cond cc = select_condition(cond, known, taken);
	if (cond.kind == ValueKind::Temp && (temps_[cond.index].flags & TF_FUSED) &&
		((t.kind == ValueKind::Temp && (temps_[t.index].flags & TF_FUSED)) ||
			(f.kind == ValueKind::Temp && (temps_[f.index].flags & TF_FUSED))))
	{
		emit_count(inst, cc);
		return;
	}
	// A known condition copies its operand.
	if (known)
		t = f = taken ? t : f;
	// The choice of the literals 1 and 0 is the condition's truth.
	if (!known && inst.type.is_integer() && kind != TypeKind::I128 && t.kind == ValueKind::Integer &&
		f.kind == ValueKind::Integer && (literal(t).high | literal(f).high) == 0 &&
		(literal(t).low | literal(f).low) == 1 && literal(t).low != literal(f).low)
	{
		const Reg d = result_reg(inst);
		Inst& set = emit1(Op::Setcc, TypeKind::Void, Operand::make_reg(d));
		set.sub = literal(t).low == 1 ? cc : invert(cc);
		emit2(Op::Movzx, TypeKind::Void, Operand::make_reg(d), Operand::make_reg(d));
		finish_result(inst, d);
		return;
	}
	// Into a register for cmov's source: its own, or r11.
	auto source = [&](Value v) {
		const Operand from = rm_operand(v, inst.type, emit_scratch_);
		if (from.kind == OperandKind::Reg)
			return from;
		if (from.kind == OperandKind::Mem)
			emit2(Op::Load, kind, Operand::make_reg(emit_scratch_), from);
		else
			load_into(emit_scratch_, from, TypeKind::I64);
		return Operand::make_reg(emit_scratch_);
	};
	const Operand ts = t == f ? Operand::make_imm(0) : source(t);
	const Reg own_t = ts.kind == OperandKind::Reg && ts.reg != emit_scratch_ ? ts.reg : kNoReg;
	uint32_t exclude = ts.kind == OperandKind::Reg && ts.reg == emit_scratch_ ? 1u << emit_scratch_ : 0;

	const Reg d = result_reg(inst, dying_reg(f), dying_reg(t), exclude);
	if (!(t == f) && d == own_t)
	{
		Inst& mov = emit2(Op::Cmov, TypeKind::Void, Operand::make_reg(d), source(f));
		mov.sub = invert(cc);
		finish_result(inst, d);
		return;
	}
	const Operand from = rm_operand(f, inst.type, d);
	if (from.kind == OperandKind::Mem)
		emit2(Op::Load, kind, Operand::make_reg(d), from);
	else
		load_into(d, from, TypeKind::I64);
	if (!(t == f))
	{
		Inst& mov = emit2(Op::Cmov, TypeKind::Void, Operand::make_reg(d), ts);
		mov.sub = cc;
	}
	finish_result(inst, d);
}

} // namespace native
