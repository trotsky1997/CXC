#pragma once

#include "native/x86/code_location.h"

#include <cstdint>
#include <vector>

#include "native/image/image.h"
#include "native/asm/inline_module.h"
#include "native/mir/mir.h"
#include "native/x86/assembler.h"
#include "support/telemetry.h"

// Native emission of one MIR function into the image's code section:
// prologue and shared epilogue from the final frame facts, each MIR
// instruction (pseudo instructions expanded with the reserved scratch
// registers r10/r11 and xmm14/xmm15), local labels, and a second pass
// that encodes every branch whose rel8 form provably fits.
namespace native {

struct AssemblyPlan;

// Image symbols of the runtime the emitted code refers to.
struct RuntimeSymbols
{
	uint32_t eh_dispatch = 0;
	uint32_t eh_uncaught = 0;
	uint32_t eh_top = 0;
	uint32_t eh_payload = 0;
	// The selector of the landing being dispatched, and the routine one
	// catch clause calls (match the clause's type, then set the selector).
	uint32_t eh_selector = 0;
    uint32_t eh_catch = 0;
    // Only the Linux x64 Course object/link model supplies genuine STT_TLS.
    bool eh_thread_local = false;
    RM eh_address(uint32_t symbol) const {
        return eh_thread_local ? RM::tls(symbol) : RM::rip(symbol, 0);
    }
	// The host model's _Unwind_Resume.
	uint32_t unwind_resume = 0;
	uint32_t i386_got = kNoLabel;
	// One external __x86_indirect_thunk_* symbol for each GPR, in order.
	uint32_t indirect_thunk_base = 0;
	// Darwin TLV lookup with a private ABI: r11 in/out, all other state preserved.
	uint32_t tlv_lookup = 0;
	// i128 division (libgcc's names): __divti3, __udivti3, __modti3,
	// __umodti3, by WideOp::Div - Div.
	uint32_t wide_division[4] = { 0, 0, 0, 0 };
	// i128/floating conversions (libgcc's names, kFloatConversionSymbols):
	// to floating, then from floating; signed, then unsigned; f32, f64, f80.
	uint32_t float_conversion[12] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
};

// What a host unwind table and LSDA describe of the last function encoded
// in the host EH model, as offsets from its start: the frame setup and
// teardown, the potentially throwing calls (each with its landing, 1 +
// its index in EhTables::landings, or 0, and the stack argument bytes
// it pushed) in address order, and the landing pads.
struct UnwindFacts
{
	struct Save
	{
		uint32_t end; // after the store
		Reg reg;
		int32_t offset; // [rbp + offset]
	};
	using CallSite = machine::ExceptionCallSite;
	uint32_t push_end = 0;  // after `push rbp`
	uint32_t frame_end = 0; // after `mov rbp, rsp`
	// Function::omit_frame_pointer: the CFA stays RSP-based; the saves'
	// pushes precede `sub rsp, reserve` (ending at reserve_end, absent when
	// reserve is 0), and an epilogue releases the reserve before its pops.
	bool frameless = false;
	uint32_t reserve = 0;
	uint32_t reserve_end = 0;
	std::vector<Save> saves;
	struct Epilogue
	{
		uint32_t leave_end;         // after its `leave` (frameless: after the stack is released)
		uint32_t ret_end;           // after its `ret`
		uint32_t thunk_capture = 0; // the tail thunk's temporary return address is on the stack
		uint32_t pop_end[13];       // frameless: after each pop, in pop order
	};
	uint32_t leave_end = 0;        // after the shared epilogue's `leave`
	uint32_t ret_end = 0;          // after its `ret`, or 0 when no shared epilogue is emitted
	uint32_t pop_end[13] = {};     // frameless: after the shared epilogue's pops
	std::vector<Epilogue> returns; // duplicated epilogues before it, in order
	// A shrink-wrapped function's prologues (each sets the frame up from
	// the entry's state), in address order; its code before the first has
	// no frame.
	struct Prologue
	{
		uint32_t start;
		uint32_t reserve_end;
		uint32_t save_end[13];
	};
	std::vector<Prologue> prologues;
	// Frameless: after each `sub rsp, n` or `add rsp, n` of a call's
	// argument area (or a block's start that closes one a noreturn call
	// left open), the argument bytes below the body's RSP.
	struct Adjust
	{
		uint32_t end;
		uint32_t args;
	};
	std::vector<Adjust> adjusts;
	uint32_t size = 0; // code bytes, before trailing jump-table data and its alignment
	std::vector<CallSite> calls;
	std::vector<uint32_t> pads;
};

struct EmitStats
{
	telemetry::Counter code_bytes = 0;
	telemetry::Counter returns = 0;
	telemetry::Counter tail_jumps = 0;
	telemetry::Counter short_branches = 0;
	telemetry::Counter long_branches = 0;
	telemetry::Counter fixups = 0;
	telemetry::Counter scratch_carried_reloads = 0;
    // Real encoder work, including discarded branch-relaxation passes.
    telemetry::Counter encode_passes=0, encode_mir_visits=0;
    telemetry::Counter relax_sweeps=0, relax_checks=0, relax_offset_queries=0, relax_prefix_steps=0;
};

// Policies for compiler-generated x86 instructions. Explicit user assembly
// encodes under its own instruction and control-flow contracts.
enum class IndirectBranch : uint8_t
{
	Keep,
	ExternalThunk,
	InlineThunk
};

struct X86CodeOptions
{
	bool sse2 = true; // the compiler's XMM path uses the SSE2 instruction set
	bool x87 = true;
	bool x87_return = true;
	bool jump_tables = true;
	bool kernel_model = false;
	bool unwind_tables = true;
	IndirectBranch indirect_branch = IndirectBranch::Keep;
	bool indirect_register_only = false;
	bool indirect_thunk_cs_prefix = false;
	bool assembly_text = false;
	uint8_t regparm = 0;
	uint8_t stack_alignment = 16;
	bool code16gcc = false; // i386 ABI in a 16-bit code segment
};

class FunctionEmitter
{
public:
	FunctionEmitter(Image& image, const RuntimeSymbols& runtime, EmitStats& stats);

	// Encodes `function` at the end of the code section and defines its
	// symbol there.
	void emit(const Function& function);
	// The exception model of the functions emitted from now on; the host
	// model records each function's unwind facts.
	void set_eh_model(EhModel model) { eh_model_ = model; }
	void set_red_zone(bool enabled) { red_zone_ = enabled; }
	void set_code_options(X86CodeOptions options)
	{
		code_options_ = options;
		asm_.record_strings(options.assembly_text);
		if (target_model::is_i386(image_.target))
			asm_.set_word_mode(options.code16gcc ? 16 : 32);
	}
	const std::vector<CodeString>& assembly_strings() const { return asm_.strings(); }
	const std::vector<InlineModuleLocation>& inline_modules() const { return inline_modules_; }
	const UnwindFacts& unwind() const { return unwind_; }
	const std::vector<CodeLocation>& locations() const { return locations_; }
	// The last function's frame displacements relative to its CFA: a
	// frame operand's displacement plus this.
	int32_t frame_base() const;

private:
	bool i386() const { return asm_.word_mode() < 64; }
	Reg select_scratch() const { return i386() ? RBX : R10; }
	Reg emit_scratch() const { return i386() ? RDI : R11; }
	unsigned operand_bytes(lowir::TypeKind kind) const;
	void generated_assembly(const AssemblyPlan& plan, const RM& exit_frame, std::vector<uint32_t>* positions = nullptr);
	std::vector<CodeLocation> locations_;
	std::vector<InlineModuleLocation> inline_modules_;
	void code_location(const Function& function, const Inst& inst);
	void encode(const Function& function);
	unsigned i386_call_padding() const;
	void prologue(const Function& function);
	void frame_reserve(const Function& function);
	void epilogue(const Function& function);
	uint32_t epilogue_body(const Function& function, uint32_t* pop_end);
	RM frame_rm(int32_t disp) const;
	int32_t rsp_disp(int32_t disp) const;
	void return_jump(const Function& function, bool last);
	void tail_jump(const Function& function, const Inst& inst);
	void ret(const Function& function, const Inst& inst, bool last);
	void argument_area(const Inst& inst);
	void shift(const Inst& inst);
	void instruction(const Function& function, const Inst& inst, uint32_t index, bool last_in_function);
	void branch(Cond cond, bool conditional, uint32_t label);
	void find_loop_heads(const Function& function);
	bool measure_short_loops(const Function& function);
	unsigned loop_pad(size_t head, uint64_t at) const;
	void relax_branches(const Function& function);
	RM rm(const Operand& op) const;
	Reg scratch(const Inst& inst, Reg avoid = kNoReg) const;
	void move_imm(Reg dst, int64_t value, bool keep_flags);
	void alu(unsigned digit, const Inst& inst);
	void compare(const Inst& inst);
	void multiply(const Inst& inst);
	void store(const Inst& inst);
	void mov(const Operand& a, const Operand& b, bool keep_flags);
	void float_move(const Inst& inst);
	void float_arith(const Inst& inst);
	void vector_op(const Inst& inst);
	void vector_special(const Inst& inst);
	void vector_move(Reg d, const Operand& src);
	Reg vector_operands(const Inst& inst);
	void float_compare(const Operand& a, const Operand& b, lowir::TypeKind type, bool signaling = false);
	void float_setcc(const Inst& inst);
	void convert(const Inst& inst);
	void x87_load(const Operand& op, lowir::TypeKind type);
	void x87_result(const Inst& inst);
	Reg bulk_register();
	void copy_bytes(const Inst& inst);
	unsigned copy_chunk_limit(const Operand& src, uint32_t bytes) const;
	void zero_bytes(const Inst& inst);
	void wide(const Inst& inst);
	void wide_float_convert(const Inst& inst);
	void wide_compare(const Inst& inst);
	void wide_half(Reg dst, const Operand& op, unsigned half);
	void wide_alu(unsigned digit, Reg dst, const Operand& op, unsigned half);
	void cmpxchg16b(const Inst& inst);
	void variadic_argument(const Inst& inst);
	void va_arg_object(const Inst& inst);
	void va_copy_bytes(const RM& home, int32_t source, uint32_t offset, uint32_t bytes);
	void eh(const Inst& inst);
	void call(const Inst& inst);
	uint32_t indirect_transfer(const RM& target, bool call, bool tail = false);
	uint32_t inline_thunk(Reg reg, bool call, bool tail);
	void loop_barrier();
	void bit_test(const Inst& inst);
	uint32_t strlen_prefix();
	void resume_terminal(const Function& function);
	void jump_table(const Inst& inst);
	void emit_tables(const Function& function);
	void address_into(Reg dst, const Operand& op);
	RM constant_rm(const Operand& fimm);
	RM scratch_rm() const;

	Image& image_;
	const RuntimeSymbols& runtime_;
	EmitStats& stats_;
	Assembler asm_;
	const Function* function_ = nullptr;
	std::vector<uint32_t> labels_;
	uint32_t epilogue_ = 0;
	uint64_t base_ = 0;
	EhModel eh_model_ = EhModel::Course;
	bool red_zone_ = true;
	X86CodeOptions code_options_;
	UnwindFacts unwind_;
	uint32_t terminal_ = 0;      // the host resume terminal's label
	bool dynamic_stack_ = false; // RSP moves (stack_alloc, pushed EH records)
	bool omit_fp_ = false;       // Function::omit_frame_pointer
	bool calls_out_ = false;     // Shared by repeated frame encodings.
	// Without a frame pointer, the saves are pushed before the reserve:
	// the frame's objects lie save_shift_ bytes lower than with a frame
	// pointer, and frame_top_ bytes lie between RSP after the prologue and
	// the CFA (frame_reserve). A function making no call needs no 16-byte
	// alignment of RSP.
	int32_t save_shift_ = 0;
	int32_t frame_top_ = 0;
	// Without a frame pointer, the bytes of a call's argument area RSP is
	// lowered by at the current instruction (`sub rsp, n` before the call,
	// `add rsp, n` after it, in one block): frame operands lie that much
	// farther from RSP.
	int32_t rsp_shift_ = 0;
	bool terminal_used_ = false;
	// Branch relaxation: per MIR instruction index, whether its branch is
	// encoded short; the first pass records the long encoding's offsets.
	std::vector<uint8_t> short_;
	std::vector<int32_t> branch_offset_;
	std::vector<uint32_t> branch_label_;
	std::vector<uint8_t> branch_conditional_; // per branch: a jcc (rel8 saves 4 bytes; a jmp 3)
	std::vector<int32_t> relax_target_;       // per branch: its target's first-encode position
	std::vector<int64_t> relax_saved_;        // per branch: bytes the short branches before it save
	bool relax_pass_ = false;
	std::vector<int32_t> block_start_;   // per block: its first-encode position
	std::vector<int32_t> loop_heads_;    // sorted: first-encode positions backward branches target
	std::vector<uint32_t> loop_near_;    // nearest back edge, for a fast subcycle
	std::vector<uint32_t> loop_last_;    // per loop head: the chosen backward branch
	std::vector<uint8_t> loop_padded_;   // per loop head: whether the second encode pads it
	std::vector<int64_t> relax_pads_;    // per loop head: the padding before it in the layout tried, summed
	std::vector<uint8_t> loop_limit_;    // allowed cycle span from loop and placement facts
	std::vector<uint8_t> loop_counted_;  // retain the existing counted-loop policy
	std::vector<int32_t> loop_barriers_; // first-encode call and opaque-assembly positions
	std::vector<int32_t> loop_bytes_;    // per loop head: an innermost short loop's bytes, else 0
	uint32_t code_window_ = 1;           // code phase required by the chosen layout
	uint32_t current_ = 0;
	Reg bulk_ = kNoReg;        // bulk_register()'s answer for the function being encoded
	uint32_t block_first_ = 0; // the block being encoded: its first instruction
	uint32_t inst_index_ = 0;  // and the instruction being encoded
	// Carried reloads: compiler-created frame homes whose value a register
	// still holds since its store in the current block.
	struct Carry
	{
		int32_t offset;
		Reg reg;
	};
	std::vector<Carry> carries_;
	std::vector<int32_t> temp_homes_;
	Reg pending_copy_ = kNoReg;
	std::vector<uint32_t> next_emitted_; // first block at or after b that emits code
	std::vector<uint32_t> chain_end_;    // jump threading: where b's jump chain ends
	std::vector<uint32_t> chain_;
	// The jump tables of the function being encoded, emitted after its code.
	struct PendingTable
	{
		uint32_t label;
		uint32_t first;
		uint32_t count;
	};
	std::vector<PendingTable> tables_;
	bool carried_reload(const Inst& inst);
	void track_carries(const Function& function, uint32_t index, uint32_t end);
	void drop_carries(Reg reg, int32_t offset);
};

} // namespace native
