#include "native/asm/binding.h"

#include <algorithm>

#include "asm/registers.h"
#include "native/asm/environment.h"
#include "native/asm/inline_module.h"
#include "native/backend_error.h"
#include "native/asm/constraints.h"

namespace native {
namespace {

using namespace asm_model;
using namespace mir_model;

[[noreturn]] void unsupported(const char* what)
{
	throw BackendError(std::string("assembly capability is not implemented yet: ") + what);
}

Reg physical(const Register& reg)
{
	const Reg key = assembly_register_key(reg);
	if (key == kNoReg)
		unsupported("this register bank or extension");
	return key;
}

unsigned width(lowir::Type type)
{
	if (wide_assembly_operand(type))
		return type.bytes * 8;
	if (type.kind() == lowir::TypeKind::V128)
		return 128;
	if (type.kind() == lowir::TypeKind::F32)
		return 32;
	if (type.kind() == lowir::TypeKind::F64)
		return 64;
	if (type.is_pointer())
		return 8 * type.pointer_bytes();
	return std::max(8u, lowir::integer_bits(type.kind()));
}

bool register_operand(const assembly::Operand& operand, unsigned number)
{
	return operand.kind == assembly::OperandKind::Register && operand.reg.bank == RegisterBank::Gpr &&
		operand.reg.number == number;
}

int64_t stack_change(const assembly::Instruction& inst)
{
	const auto& name = inst.mnemonic;
	const auto& ops = inst.operands;
	if (ops.size() == 2 && register_operand(ops[0], RSP) && ops[0].reg.bits == 64 &&
		ops[1].kind == assembly::OperandKind::Immediate && ops[1].immediate <= INT32_MAX)
	{
		if (name == "sub" || name == "subq")
			return ops[1].immediate;
		if (name == "add" || name == "addq")
			return -static_cast<int64_t>(ops[1].immediate);
	}
	for (const auto& operand : ops)
		if (register_operand(operand, RSP) || register_operand(operand, RBP))
			unsupported("unwinding assembly with an untracked stack or frame register operation");
	if (name == "push" || name == "pushq" || name == "pop" || name == "popq")
	{
		if (ops.size() != 1 || (ops[0].bits != 0 && ops[0].bits != 64) ||
			(ops[0].kind == assembly::OperandKind::Register && ops[0].reg.bits != 64))
			unsupported("unwinding assembly with a non-word stack operation");
		return name[1] == 'u' ? 8 : -8;
	}
	if (name.compare(0, 3, "ret") == 0 || name.compare(0, 4, "iret") == 0 || name == "enter" || name == "leave" ||
		name.compare(0, 4, "push") == 0 || name.compare(0, 3, "pop") == 0)
		unsupported("unwinding assembly with an untracked stack instruction");
	return 0;
}

// Compute the additional stack depth at each inline call from the already
// parsed template. Every edge into a local label must agree on that depth.
void plan_unwinding_calls(AssemblyPlan& plan, const lowir::AssemblyTemplate& definition)
{
	const auto& instructions = plan.instructions;
	std::vector<int64_t> depth(instructions.size() + 1, -1);
	std::vector<uint32_t> work;
	auto enter = [&](uint32_t i, int64_t stack) {
		if (stack < 0 || stack > INT32_MAX || (i == instructions.size() && stack != 0))
			unsupported("unwinding assembly with an unbalanced stack");
		if (depth[i] == -1)
		{
			depth[i] = stack;
			if (i < instructions.size())
				work.push_back(i);
		}
		else if (depth[i] != stack)
			unsupported("unwinding assembly with conflicting stack depths");
	};
	enter(0, 0);
	for (size_t next = 0; next < work.size(); ++next)
	{
		const uint32_t i = work[next];
		const auto& inst = instructions[i];
		const auto& name = inst.mnemonic;
		const int64_t stack = depth[i];
		if (inst.data)
			unsupported("unwinding assembly with executable data");
		if (inst.label || inst.alignment)
		{
			enter(i + 1, stack);
			continue;
		}
		if (name == "call" || name == "callq")
		{
			if (inst.operands.size() != 1 || inst.operands[0].kind == assembly::OperandKind::Label ||
				(stack & 15) != 0 || (definition.properties & AP_STACK) == 0)
				unsupported("unwinding assembly call requires an ABI call and an aligned stack");
			plan.unwind_calls.push_back({ i, static_cast<uint32_t>(stack) });
		}
		if (!name.empty() && (name[0] == 'j' || name.compare(0, 4, "loop") == 0))
		{
			if (inst.operands.size() != 1 || inst.operands[0].kind != assembly::OperandKind::Label ||
				inst.operands[0].external_label || inst.operands[0].label >= instructions.size())
				unsupported("unwinding assembly with a nonlocal jump");
			enter(inst.operands[0].label, stack);
			if (name == "jmp" || name == "jmpq")
				continue;
		}
		enter(i + 1, stack + stack_change(inst));
	}
	std::sort(plan.unwind_calls.begin(), plan.unwind_calls.end(),
		[](const AssemblyPlan::UnwindCall& a, const AssemblyPlan::UnwindCall& b) {
			return a.instruction < b.instruction;
		});
}

void expand_symbol(std::string& source, std::vector<assembly::SymbolUse>& symbols, SymbolReference reference,
	Dialect dialect, bool immediate, bool memory, unsigned address_bits)
{
	if (immediate && dialect == Dialect::Att)
		source += '$';
	if (memory && dialect == Dialect::Intel)
		source += address_bits == 64 ? "[rip + " : "[";
	assembly::append_symbol_use(source, symbols, reference);
	if (memory && dialect == Dialect::Intel)
		source += ']';
	else if (memory && address_bits == 64)
		source += "(%rip)";
}

void expand(std::string& source, const lowir::AssemblyModule& module, const lowir::AssemblyTemplate& definition,
	const AssemblyPlan& plan, std::vector<assembly::SymbolUse>& symbols, std::vector<assembly::LabelUse>& labels,
	unsigned address_bits)
{
	for (uint32_t i = 0; i < definition.piece_count; ++i)
	{
		const Piece& piece = module.pieces[definition.first_piece + i];
		if (piece.kind == PieceKind::Text)
		{
			source.append(module.text, piece.first, piece.count);
			continue;
		}
		if (piece.kind == PieceKind::Unique)
		{
			// Each parsed packet has its own label namespace. The emitter
			// allocates fresh label identities for every cloned occurrence.
			source += '0';
			continue;
		}
		if (piece.format == Format::Suffix)
		{
			const unsigned bits = piece.bits != 0
				? piece.bits
				: width(module.operands[definition.first_operand + piece.operand].type);
			const lowir::TypeKind kind = module.operands[definition.first_operand + piece.operand].type.kind();
			const char suffix = kind == lowir::TypeKind::F32 ? 's'
				: kind == lowir::TypeKind::F64               ? 'l'
				: kind == lowir::TypeKind::F80               ? 't'
				: bits == 8                                  ? 'b'
				: bits == 16                                 ? 'w'
				: bits == 32                                 ? 'l'
				: bits == 64                                 ? 'q'
															 : 0;
			if (suffix == 0)
				throw BackendError("invalid assembly mnemonic width modifier");
			source += suffix;
			continue;
		}
		if (plan.locations[piece.operand] == AL_LABEL)
		{
			if (piece.format != Format::Default && piece.format != Format::Label)
				unsupported("this outgoing label formatting modifier");
			const std::string marker = "__cppgm_label";
			labels.push_back(assembly::LabelUse{
				static_cast<uint32_t>(source.size()), static_cast<uint32_t>(marker.size()), piece.operand });
			source += marker;
			continue;
		}
		if (plan.locations[piece.operand] == AL_SYMBOL)
		{
			if (piece.format != Format::Default && piece.format != Format::Bare && piece.format != Format::Address)
				unsupported("this symbol formatting modifier");
			expand_symbol(source, symbols, plan.symbols[piece.operand], definition.dialect,
				piece.format == Format::Default, piece.format == Format::Address, address_bits);
			continue;
		}
		if (plan.locations[piece.operand] == AL_IMMEDIATE)
		{
			lowir::Literal bits = plan.constants[piece.operand];
			if (piece.format == Format::Negated)
			{
				bits.low = uint64_t(0) - bits.low;
				bits.high = ~bits.high + (bits.low == 0);
			}
			if (bits.high != 0 && (bits.high != ~uint64_t(0) || static_cast<int64_t>(bits.low) >= 0))
				unsupported("immediates exceeding 64 bits");
			if (piece.format != Format::Default && piece.format != Format::Bare && piece.format != Format::Negated &&
				piece.format != Format::Address)
				unsupported("this immediate formatting modifier");
			if (definition.dialect == Dialect::Att && piece.format == Format::Default)
				source += '$';
			const bool bracket = piece.format == Format::Address && definition.dialect == Dialect::Intel;
			if (bracket)
				source += '[';
			source += bits.high != 0 ? std::to_string(static_cast<int64_t>(bits.low)) : std::to_string(bits.low);
			if (bracket)
				source += ']';
			continue;
		}
		const Reg r = plan.registers[piece.operand];
		if (plan.locations[piece.operand] == AL_MEMORY)
		{
			if (piece.format != Format::Default)
				unsupported("this memory formatting modifier");
			if (r == kNoReg)
				expand_symbol(
					source, symbols, plan.symbols[piece.operand], definition.dialect, false, true, address_bits);
			else
			{
				const Register address{ RegisterBank::Gpr, r, static_cast<uint16_t>(address_bits), 0 };
				const std::string name = assembly::register_name(address);
				source += definition.dialect == Dialect::Att ? "(%" + name + ")" : "[" + name + "]";
			}
			continue;
		}
		if (piece.format == Format::Address)
		{
			if (!is_gpr(r))
				unsupported("noninteger register address");
			const std::string name = assembly::register_name(
				Register{ RegisterBank::Gpr, r, static_cast<uint16_t>(address_bits), 0 });
			source += definition.dialect == Dialect::Att ? "(%" + name + ")" : "[" + name + "]";
			continue;
		}
		const RegisterBank bank = r < 16 ? RegisterBank::Gpr : r < 48 ? RegisterBank::Vector : RegisterBank::Mask;
		Register reg{ bank,
			static_cast<uint8_t>(r < 16 ? r
					: r < 48            ? r - 16
										: r - 48),
			static_cast<uint16_t>(assembly_vector_register(r) &&
						!wide_assembly_operand(module.operands[definition.first_operand + piece.operand].type)
					? 128
					: width(module.operands[definition.first_operand + piece.operand].type)),
			0 };
		if (piece.bits != 0)
			reg.bits = piece.bits;
		reg.offset = piece.offset;
		if (piece.format != Format::Default && piece.format != Format::Bare)
			unsupported("this register formatting modifier");
		const std::string name = assembly::register_name(reg);
		if (name.empty())
			throw BackendError("assembly modifier requests an invalid register view");
		if (definition.dialect == Dialect::Att && piece.format != Format::Bare)
			source += '%';
		source += name;
	}
}

} // namespace

std::shared_ptr<AssemblyPlan> prepare_assembly_source(const lowir::AssemblyModule& module, uint32_t id,
	const lowir::FunctionBody& body, const std::vector<lowir::Value>& arguments, std::string& source,
	std::vector<assembly::SymbolUse>& symbols, std::vector<assembly::LabelUse>& labels,
	const lowir::Program* kernel_memory)
{
	const lowir::AssemblyTemplate& definition = module.templates[id];
	auto plan = std::make_shared<AssemblyPlan>();
	plan->definition = id;
	for (uint32_t i = 0; i < definition.operand_count; ++i)
		if ((module.operands[definition.first_operand + i].flags & AO_EXIT_TAG) != 0)
			plan->exit_operand = i;
	for (uint32_t i = 0; i < definition.operand_count; ++i)
		if ((module.operands[definition.first_operand + i].flags & AO_FLAG) != 0 &&
			module.operands[definition.first_operand + i].type.kind() == lowir::TypeKind::I128)
			unsupported("128-bit flag outputs");
	uint64_t clobbers = 0;
	for (uint32_t i = 0; i < definition.clobber_count; ++i)
	{
		const Register& view = module.clobbers[definition.first_clobber + i];
		// The packet retains these writes. Both aliases of the x87/MMX
		// register file and the tile registers are outside MIR allocation.
		// Compiler-generated x87 values are in memory at assembly boundaries.
		if (view.bank == RegisterBank::X87 || view.bank == RegisterBank::Mmx ||
			(view.bank == RegisterBank::Tile && body.pointer_bytes == 8))
			continue;
		const Reg reg = physical(view);
		if (reg == RSP || reg == RBP)
			unsupported("stack or frame register clobbers");
		clobbers |= assembly_register_bit(reg);
	}
	static_cast<AssemblyBinding&>(*plan) = assign_assembly_operands(
		module, definition, clobbers, body, arguments, kernel_memory);
	plan->writes = static_cast<uint32_t>(clobbers);
	for (uint32_t i = 0; i < definition.operand_count; ++i)
	{
		const lowir::AssemblyOperand& operand = module.operands[definition.first_operand + i];
		if (plan->registers[i] == kNoReg)
			continue;
		const uint32_t bit = ordinary_assembly_mask(plan->registers[i]) | ordinary_assembly_mask(plan->second(i));
		plan->writes |= bit; // input setup also overwrites its selected register
		if ((operand.flags & AO_READ) != 0 || plan->locations[i] == AL_MEMORY)
			plan->reads |= bit;
	}
	expand(source, module, definition, *plan, symbols, labels, 8 * body.pointer_bytes);
	return plan;
}

std::shared_ptr<const AssemblyPlan> bind_assembly(const lowir::AssemblyModule& module, uint32_t id,
	const lowir::FunctionBody& body, const std::vector<lowir::Value>& arguments, AssemblyEnvironment& environment,
	Target target, const lowir::Program* kernel_memory, bool code16gcc)
{
	std::string source;
	std::vector<assembly::SymbolUse> symbols;
	std::vector<assembly::LabelUse> labels;
	std::shared_ptr<AssemblyPlan> plan = prepare_assembly_source(
		module, id, body, arguments, source, symbols, labels, kernel_memory);
	const lowir::AssemblyTemplate& definition = module.templates[id];
	plan->may_unwind = (definition.properties & AP_UNWIND) != 0;
	if (plan->may_unwind && target != Target::Linux)
		unsupported("unwinding x86 inline assembly requires Linux x86-64");
	try
	{
		auto expander = environment.snapshot(definition.environment);
		auto lines = expander.expand(assembly::module_lines(source, symbols, labels));
		if (inline_has_sections(lines))
		{
			if (plan->may_unwind)
				unsupported("unwinding assembly with separate sections");
			if (target != Target::Linux && !target_model::is_i386(target))
				unsupported("inline assembly sections require ELF");
			plan->module = build_inline_module(lines, definition.dialect, target, code16gcc);
		}
		else
		{
			assembly::ModuleLine expanded;
			for (const auto& line : lines)
			{
				assembly::append_module_line(expanded, line);
				expanded.text += '\n';
			}
			assembly::Syntax syntax;
			syntax.dialect = definition.dialect;
			syntax.register_prefix = definition.dialect == asm_model::Dialect::Att;
			syntax.power_alignment = target == Target::MacOS;
			syntax.named_externals = target == Target::Linux || target_model::is_i386(target);
			if (target_model::is_i386(target))
				syntax.code_bits = code16gcc ? 16 : 32;
			syntax.code16gcc = code16gcc;
			plan->instructions = assembly::parse(
				expanded.text, definition.dialect, expanded.symbols, expanded.labels, nullptr, &syntax);
			if (plan->may_unwind)
				plan_unwinding_calls(*plan, definition);
			if (!plan->unwind_calls.empty())
				plan->writes |= kCallerSavedGprs | kAllXmms;
			if (syntax.named_externals && inline_has_symbol_names(plan->instructions))
				plan->module = build_inline_module(plan->instructions, target,
					plan->unwind_calls.empty() ? nullptr : &plan->module_instruction_positions);
		}
	}
	catch (const assembly::AssemblyError& error)
	{
		throw BackendError("assembly line " + std::to_string(error.line) + ": " + error.message);
	}
	const std::vector<uint32_t> targets = append_assembly_exits(*plan, definition);
	if (plan->module)
		for (const auto& exit : plan->module->exits)
		{
			if (exit.operand >= targets.size() || targets[exit.operand] == lowir::kNoId)
				throw BackendError("invalid outgoing assembly label reference");
			plan->module_exit_targets.push_back(targets[exit.operand]);
		}
	return plan;
}

} // namespace native
