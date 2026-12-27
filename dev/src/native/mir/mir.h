#pragma once

#include <cstdint>
#include <memory>
#include <vector>

#include "lowir/program.h"
#include "native/mir/eh_tables.h"
#include "native/mir/operand.h"

// The machine IR of the native backend: one x86-64 function at a time,
// with physical registers, final frame offsets and the call/ABI facts that
// native emission consumes. The MIR dump (native/mir/mir_writer.h) is a view
// of exactly this model. Pseudo instructions (`ret r`, `copy_bytes`,
// `eh_push`, the f80 and i128 forms) are expanded only by the emitter.
//
// Two exception models (native/mir/eh_tables.h): the course's
// handler-stack runtime ABI and the host's Itanium tables.
namespace native {

struct AssemblySites;

// The condition codes (Cond), operations (Op, ConvKind, WideOp), instruction
// flags (InstFlag) and frame binding kinds (BindingKind) are the shipped
// vocabulary headers native/mir/registers.h and mir_model.h, which operand.h
// brings into this namespace.

struct Inst
{
	Op op;
	lowir::TypeKind type = lowir::TypeKind::Void;  // T of typed forms
	lowir::TypeKind type2 = lowir::TypeKind::Void; // conversion destination
	uint8_t sub = 0;                               // Cond, ConvKind, WideOp, compare predicate; Call: narrow_arguments
	uint16_t flags = 0;
	uint8_t nops = 0;
	uint32_t aux = 0;      // Call: argument register mask; Copy/Zero: bytes; EhPush: kind; EhCatch: selector;
						   // Jcc: advisory taken probability per mille (0: unspecified)
	uint32_t aux2 = 0;     // Call: stack bytes; Copy/Zero: alignment; EhPush: frame-slot record offset
						   // Jcc: nonzero identity of a deliberately copied prediction site
	uint32_t location = 0; // 1 + index of the LowIR debug location
	uint32_t eh = 0;       // host EH Call: 1 + its landing (EhTables::landings), 0: none
	Operand ops[3];
};

// A call's `sub`: the integer argument registers whose bits 32-63 the callee
// does not read (bit k: kArgGprs[k]; bit 6: rax, a variadic call's vector
// count). A host object's narrow integer arguments: psABI 3.2.3 leaves the
// bits above their width unspecified, so a callee extends what it reads.
inline uint8_t pack_narrow_arguments(uint32_t gprs)
{
	uint8_t bits = (gprs & (1u << RAX)) ? 0x40 : 0;
	for (unsigned k = 0; k < 6; ++k)
		if (gprs & (1u << kArgGprs[k]))
			bits |= static_cast<uint8_t>(1u << k);
	return bits;
}

inline uint32_t narrow_arguments(const Inst& call)
{
	uint32_t gprs = (call.sub & 0x40) ? 1u << RAX : 0u;
	for (unsigned k = 0; k < 6; ++k)
		if (call.sub & (1u << k))
			gprs |= 1u << kArgGprs[k];
	return gprs;
}

// One ABI location of a parameter or result: a register, or an incoming
// stack offset from RBP. Two-eightbyte values have two entries.
struct AbiPart
{
	Reg reg = kNoReg; // kNoReg: `[rbp+stack]`; 0xfe: st0
	int32_t stack = 0;
	lowir::TypeKind type = lowir::TypeKind::I64;
};

struct AbiParam
{
	lowir::NameId name = 0;
	lowir::Type type;
	uint32_t first_part = 0;
	uint32_t part_count = 0;
};

// A named frame location shown in the dump: `param-slot %x`, `slot $x`,
// `temp %x`. Synthetic names (the register save area) use `label`.
struct FrameBinding
{
	BindingKind kind;
	lowir::NameId name;
	const char* label;
	int32_t offset;
	lowir::Type type;
};

struct Block
{
	lowir::NameId name; // 0 for an edge block
	uint32_t edge_from; // edge blocks: the LowIR predecessor and
	uint32_t edge_to;   // successor names
	uint32_t first;
	uint32_t count;
	bool landing; // a host landing pad (named by its landing block)
	// O2+: mostly reached from the block laid out before it, so padding here
	// would run each time.
	bool fallen_into;
	// O2+: candidate repeated code, including transfers between loop blocks.
	bool loop;
	// Every exit of the innermost loop tests a stepped counter.
	bool counted;
};

struct DebugSlot
{
	lowir::SlotId slot;
	int32_t offset;
};

// Actual selected direct call boundary, recorded for scoped observations.
struct AbiCallBoundary
{
    uint32_t symbol;
    lowir::TypeKind return_type;
    Reg return_register;
    uint8_t return_part_count;
    uint32_t argument_mask, stack_bytes;
    lowir::InstId lowir_instruction=lowir::kNoId;
};
struct Function
{
	lowir::SymbolId symbol = lowir::kNoId;
	std::vector<AbiParam> params;
	std::vector<AbiPart> parts;
    // The owning ObjectCompiler chooses this before resetting a function.
    bool record_abi_calls=false;
    std::vector<AbiCallBoundary> abi_calls;
	lowir::Type return_type;
	AbiPart return_parts[2];
	uint8_t return_part_count = 0;
	uint8_t word_bytes = 8;
	uint32_t stack_size = 0;
	uint32_t scratch_bytes = 0;
	int32_t scratch_offset = 0;
	uint32_t preserve_mask = 0;  // callee-saved GPRs used
	int32_t preserve_offset = 0; // save area start (negative; -stack_size: the frame's bottom)
	std::vector<FrameBinding> bindings;
	std::vector<DebugSlot> debug_slots;
	std::vector<Block> blocks;
	// The blocks' instruction ranges, ascending (laid-out MIR leaves the
	// branches it dropped between them).
	std::vector<Inst> insts;
	std::shared_ptr<AssemblySites> assembly; // allocated only for user assembly
	std::vector<lowir::DebugLocation> locations;
	// Jump-table and indirect-jump destinations, each instruction a range.
	std::vector<uint32_t> jump_targets;
	std::vector<lowir::CodeLabel> code_labels;
	bool variadic = false;
	// Course EH: eh_push places its handler record below the static frame
	// rather than in a frame slot (native/runtime/eh_record.h).
	bool eh_records_pushed = false;
	// O1+: the selector laid out the branches (select/branch_layout.cpp):
	// a block may fall through to the next one, and the encoding follows
	// the blocks and branches as they are.
	bool branches_laid_out = false;
	// Block placement computed the blocks' fallthrough estimates.
	bool placement_valid = false;
	// O1+: a return before the function's end has its own epilogue (no
	// jump to the shared one).
	bool duplicate_epilogues = false;
	// O1+: copy_bytes and zero_bytes through 128 bytes are direct
	// (select/bulk_policy.h).
	bool wide_bulk = false;
	// O2+: loop heads start on a fetch boundary, nops before them.
	bool align_loops = false;
	// A cold function (cold=yes), optimized for size: its loop heads are
	// not aligned and its layout copies no tests or tails.
	bool cold = false;
	// Host model: no RBP frame where fixed-stack facts permit it (baseline
	// user assembly keeps its frame). The layout stays below a
	// virtual RBP (the saved-RBP slot left unused): the prologue reserves
	// stack_size + 8 less the saves and pushes them, so a frame operand
	// [rbp + d] is encoded [rsp + stack_size + d] (plus the argument area
	// a call's `sub rsp, n` opened, until its `add rsp, n`). Only for
	// bodies where RSP moves by nothing else (no other rsp or rbp register
	// operand, stack_alloc, va_start/va_arg, i128 conversion call through
	// the stack).
	bool omit_frame_pointer = false;
	// O1+, frameless functions only: the blocks before the first prologue
	// block (Op::Prologue) run without the frame: no frame operand, no call,
	// no callee-saved register; each edge into the rest sets it up
	// (select/shrink_wrap.cpp).
	bool shrink_wrapped = false;
	// Local objects aligned beyond 16 (7.6.2, 3.11) have homes from
	// aligned_disp through aligned_disp + aligned_bytes. Their operands use
	// offsets from R12, where the prologue rounds rbp + aligned_disp up to
	// aligned_base. Other frame operands keep their ordinary base.
	// aligned_base: that alignment (0: none).
	uint32_t aligned_base = 0;
	int32_t aligned_disp = 0;
	uint32_t aligned_bytes = 0;
	EhTables eh;

	void clear()
	{
		symbol = lowir::kNoId;
		params.clear();
		parts.clear();
        abi_calls.clear();
		return_part_count = 0;
		word_bytes = 8;
		stack_size = scratch_bytes = 0;
		scratch_offset = 0;
		preserve_mask = 0;
		preserve_offset = 0;
		bindings.clear();
		debug_slots.clear();
		blocks.clear();
		insts.clear();
		assembly.reset();
		locations.clear();
		jump_targets.clear();
		code_labels.clear();
		variadic = false;
		eh_records_pushed = false;
		branches_laid_out = false;
		placement_valid = false;
		duplicate_epilogues = false;
		wide_bulk = false;
		align_loops = false;
		cold = false;
		omit_frame_pointer = false;
		shrink_wrapped = false;
		aligned_base = aligned_bytes = 0;
		aligned_disp = 0;
		eh.clear();
	}
};

// The registers a function reserves from allocation: R12, the base of its
// over-aligned local objects (Function::aligned_base).
inline uint32_t reserved_gprs(const Function& function)
{
	return function.aligned_base != 0 ? 1u << R12 : 0u;
}

// Whether an undisplaced frame home belongs to the over-aligned slots.
inline bool in_aligned_region(const Function& function, int32_t disp)
{
	return function.aligned_base != 0 && disp >= function.aligned_disp &&
		disp <= function.aligned_disp + static_cast<int32_t>(function.aligned_bytes);
}

// The program-level MIR facts: startup hooks, and the declared external C
// `atexit` the standalone runtime defines (its callbacks run after the
// entry function returns, most recent first, before the fini hook).
struct Startup
{
	std::vector<lowir::SymbolId> constructors;
	std::vector<lowir::SymbolId> destructors;
	lowir::SymbolId init = lowir::kNoId;
	lowir::SymbolId entry = lowir::kNoId;
	lowir::SymbolId fini = lowir::kNoId;
	lowir::SymbolId atexit = lowir::kNoId;
	uint32_t entry_params = 0;
};

} // namespace native
