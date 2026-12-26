#pragma once

#include <cstdint>
#include <map>
#include <vector>

#include "lowir/program.h"
#include "native/mir/mir.h"
#include "native/asm/binding.h"
#include "native/asm/environment.h"
#include "native/select/call_abi.h"
#include "native/select/selector.h"
#include "native/select/selector_facts.h"
#include "native/select/selector_state.h"
#include "native/select/operand_roles.h"

// The per-function selector (its data in selector_state.h). One
// FunctionSelector is reused for every function of a program. The work is
// split by phase:
//   analysis.cpp     CFG, slot promotion, aliases, uses, folding decisions
//   allocation.cpp   clobber masks, register choice, frame homes
//   operands.cpp     operand resolution, scratch loads, parallel moves
//   emit_values.cpp  value-producing instructions
//   emit_divide.cpp  integer division and remainder (constant divisors)
//   emit_calls.cpp   calls, parameters, returns, variadic state
//   emit_control.cpp terminators, phi edge transfers, EH, block driver
//   host_eh.cpp      the host EH model's static handler records
//   host_eh_tables.cpp its chains, type table and selector translation
//   branch_layout.cpp  O1+: jump threading and fall-through branches in the MIR
//   global_allocation.cpp  O0: function-level registers (hulls)
//   register_allocation.cpp  O1+: function-level registers (live ranges)
namespace native {

class FunctionSelector : private SelectorState
{
public:
	FunctionSelector(const lowir::Program& program, SelectStats& stats);

	void select(lowir::SymbolId symbol, Function& out, uint32_t extra_preserved_gprs);
	void set_eh_model(EhModel model) { eh_model_ = model; }
	void set_position_independent(bool enabled) { position_independent_ = enabled; }
	void set_target(Target target) { assembly_target_ = target; }
	void set_static_elf_tls(bool on) { static_elf_tls_=on; }
	void set_i386_abi(uint8_t regparm, uint8_t stack_alignment, bool code16gcc)
	{
		i386_ = true;
		code16gcc_ = code16gcc;
		regparm_ = regparm;
		stack_alignment_ = stack_alignment;
		select_scratch_ = RBX;
		emit_scratch_ = RDI;
		caller_saved_gprs_ = (1u << RAX) | (1u << RCX) | (1u << RDX);
		allocatable_gprs_ = caller_saved_gprs_ | (1u << RSI);
		callee_saved_gprs_ = (1u << RBX) | (1u << RSI) | (1u << RDI);
	}
	uint32_t stack_word() const { return i386_ ? 4 : 8; }
	bool i386_pair(lowir::Type type) const { return i386_ && type.kind() == lowir::TypeKind::I64; }
	void copy_i386_pair(const Operand& to, const Operand& from);
	void set_sse2(bool enabled) { sse2_ = enabled; }
	void set_jump_tables(bool enabled) { jump_tables_ = enabled; }
	void set_kernel_model(bool enabled) { kernel_model_ = enabled; }
	void set_optimization_level(int level) { level_ = level; }

	// ---- analysis.cpp
	void reset(lowir::SymbolId symbol, Function& out);
	void build_cfg();
	void reachable_preds();
	void analyze_slots();
	void resolve_aliases();
	lowir::Value literal_operation(const lowir::Instruction& inst);
	void find_scaled_offsets();
	void count_uses();
	void eliminate_dead();
	void place_uses();
	void find_addresses();
	void find_folds();
	bool fold_mask_load(lowir::Value value, lowir::Value mask, uint32_t and_id);
	void find_rmw();
	void find_high_products();
	void emit_high_product(const lowir::Instruction& inst);
	void find_byte_booleans();
	void extend_lifetimes();
	lowir::Value resolve(lowir::Value value) const;
	int32_t index_shift(const lowir::Instruction& index) const;
	uint32_t magnitude_source(const lowir::Instruction& copy, uint32_t& masked) const;
	lowir::Type type_of(lowir::Value value) const;
	const lowir::Literal& literal(lowir::Value value) const;
	lowir::Value add_literal(const lowir::Literal& bits);
	bool alias_compatible(lowir::Type to, lowir::Type from) const;
	bool known_boolean(uint32_t temp, unsigned depth = 0) const;
	lowir::TypeKind compare_width(const lowir::Instruction& compare, const Operand& left) const;
	void find_low_reads();
	bool canonical_step(lowir::Value v) const;
	bool low_read(uint32_t temp) const { return temp < low_read_.size() && low_read_[temp] != 0; }
	void normalize_result(const lowir::Instruction& inst, Reg reg, lowir::TypeKind type);
	bool sunk_compare(uint32_t inst) const;
	void fuse_atomic(uint32_t inst);
	bool flag_result(const lowir::Instruction& inst) const;
	bool expected_literal(const lowir::Instruction& inst, Operand& value) const;
	int32_t read_pos(uint32_t inst) const;
	bool live(uint32_t inst) const { return (marks_[inst] & (IM_DEAD | IM_REACHABLE)) == IM_REACHABLE; }
	template<typename F>
	void for_each_inst(F f);
	void note_use(lowir::Value value, uint32_t inst, uint32_t block, int32_t pos, bool value_use);
	bool address_expr(uint32_t inst, AddrExpr& expr) const;

	const std::shared_ptr<const AssemblyPlan>& assembly_plan(const lowir::Instruction& inst) const;
	void emit_assembly(const lowir::Instruction& inst);
	void emit_assembly_effect(
		const lowir::Instruction& inst, const std::shared_ptr<const AssemblyPlan>& plan, int32_t exit);
	bool direct_assembly(const lowir::Instruction& inst, const std::shared_ptr<const AssemblyPlan>& plan);
	Operand fixed_assembly_address(lowir::Value value) const;
	Operand assembly_input(const lowir::AssemblyOperand& operand, lowir::Value value, Reg reg, bool memory);
	Operand wide_assembly_input(const lowir::AssemblyOperand& operand, lowir::Value value);
	void assembly_transfer(Reg reg, const Operand& memory, bool store, unsigned bytes);
	mutable std::map<uint32_t, std::shared_ptr<const AssemblyPlan>> assembly_plans_;
	AssemblyEnvironment& assembly_environment() const;
	mutable std::unique_ptr<AssemblyEnvironment> assembly_environment_;

	void find_wide_parts();
	void find_incoming_words();
	void place_incoming_words();
	void bind_incoming_words();
	void stage_incoming_words(uint32_t root, uint32_t incoming);
	bool receive_incoming_words(const lowir::Instruction& inst, const CallLayout& layout);
	const WordPair* wide_parts(lowir::Value value) const;
	Move wide_word_move(lowir::Value value, Operand destination);
	bool stage_wide_parts(lowir::Value value, const CallLayout& layout, const ArgLayout& arg, uint32_t& mask,
		std::vector<std::pair<Reg, uint32_t>>& late, uint32_t& late_mask);
	bool return_wide_parts(lowir::Value value);
	bool store_wide_parts(const lowir::Instruction& inst);
	template<typename F>
	void for_each_operand(const lowir::FunctionBody& body, const lowir::Instruction& inst, F f) const
	{
		using lowir::Opcode;
		using lowir::TypeKind;
		using lowir::ValueKind;
		if (wide_parts_.empty())
		{
			native::for_each_operand(body, inst, f);
			return;
		}
		auto consume = [&](lowir::Value v, bool split) {
			const WordPair* pair = split ? wide_parts(v) : nullptr;
			if (pair != nullptr)
			{
				f(pair->lo, OperandRole::Value);
				f(pair->hi, OperandRole::Value);
			}
			else
				f(v, OperandRole::Value);
		};
		if (inst.op == Opcode::Return && inst.type.kind() == TypeKind::I128)
		{
			consume(inst.ops[0], true);
		}
		else if (inst.op == Opcode::Store && inst.type.kind() == TypeKind::I128 &&
			(inst.flags & lowir::IF_VOLATILE) == 0)
		{
			consume(inst.ops[0], true);
			f(inst.ops[1], OperandRole::Storage);
		}
		else if (inst.op == Opcode::Call)
		{
			if (inst.ops[0].kind != ValueKind::Symbol)
				f(inst.ops[0], OperandRole::Value);
			const lowir::Signature* sig = program_.call_boundary(inst);
			const lowir::Parameter* params = sig != nullptr ? program_.parameters_of(*sig) : nullptr;
			for (uint32_t k = 0; k < inst.extra_count; ++k)
			{
				const lowir::Value v = body.operands[inst.extra_first + k];
				const bool split = sig != nullptr &&
					(k < sig->parameter_count
							? params[k].pass == ir_model::PPM_DIRECT && params[k].type.kind() == TypeKind::I128
							: v.kind == ValueKind::Temp && body.temps[v.index].type.kind() == TypeKind::I128);
				consume(v, split);
			}
		}
		else
			native::for_each_operand(body, inst, f);
	}

	// ---- allocation.cpp
	void inst_clobbers(uint32_t inst, uint32_t& clobber, uint32_t& early);
	void prepass_block(uint32_t block);
	void compute_clobbers();
	void retained_uses(uint32_t block, const int32_t* first_clobber, const int32_t* first_early);

	// ---- register_allocation.cpp (O1+ function-level registers)
	void allocate_globals_precise();
	bool exceptional_edges();
	void loop_depths();
	void block_weights();
	bool iteration_guard(uint32_t loop, uint32_t header, const std::vector<uint32_t>& inner,
		const std::vector<uint32_t>& parent, const lowir::Instruction& branch, bool continue_true) const;
	void collect_uses(const std::vector<int32_t>& index);
	void live_ranges();
	void assign_registers();
	void install_splits(
		const std::vector<std::pair<uint32_t, uint32_t>>& split, std::vector<std::pair<uint32_t, uint32_t>>& homed);
	Reg choose_register(uint32_t c, uint32_t first, uint32_t past, Reg web, Reg tied, Reg mate = kNoReg);
	void emission_facts();
	void hint_chain(lowir::Value v, uint32_t block, Reg reg, bool firm = false);
	bool computed_from(uint32_t g, uint32_t from) const;
	bool forms_address(const lowir::Instruction& inst) const;

	// ---- global_allocation.cpp
	void allocate_globals();
	void global_hulls(std::vector<uint32_t>& candidates);
	uint32_t range_clobbers(int32_t first, int32_t last) const;
	void layout_slots();
	Reg allocate(uint32_t temp, uint32_t exclude, Reg prefer0 = kNoReg, Reg prefer1 = kNoReg);
	void bind(uint32_t temp, Reg reg);
	void release(Reg reg);
	// Counts an allocation that found the class's registers held.
	void note_busy(uint32_t pool);
	void release_dying(int32_t pos);
	void retire_dying();
	int32_t frame_alloc(uint64_t bytes, uint32_t align);
	int32_t home_of(uint32_t temp);
	void add_binding(BindingKind kind, lowir::NameId name, int32_t offset, lowir::Type type);
	bool dies_here(uint32_t temp) const;
	bool hull_ends(uint32_t temp, int32_t pos) const;
	void note_hull_last_uses(uint32_t block);
	void finish_frame();
	uint32_t i386_frame_saves() const;

	// ---- operands.cpp
	SymbolAccess symbol_access(uint32_t symbol) const;
	Operand symbol_operand(uint32_t symbol, int32_t addend) const;
	Operand symbol_memory(uint32_t symbol, int32_t addend, Reg scratch);
	Operand reg_operand(lowir::Value value, lowir::Type type, Reg scratch);
	Operand rm_operand(lowir::Value value, lowir::Type type, Reg scratch);
	Operand address_operand(lowir::Value storage, Reg scratch);
	Operand lazy_operand(const AddrExpr& expr, Reg scratch, Reg spare = kNoReg);
	Operand frame_home_operand(int32_t home, int64_t displacement = 0) const;
	Reg temp_reg_or_load(uint32_t temp, Reg scratch);
	Operand temp_location(uint32_t temp, Reg scratch);
	Operand temp_location(uint32_t temp) { return temp_location(temp, select_scratch_); }
	Operand imm_for(lowir::Value value, lowir::Type type) const;
	Operand memory_value_operand(lowir::Value value, lowir::Type type);
	bool fits_imm32(const Operand& op) const;
	void load_into(Reg dst, const Operand& src, lowir::TypeKind type);
	void materialize_address(Reg dst, const AddrExpr& expr, bool exclusive = false);
	bool small_register_moves(std::vector<Move>& moves);
	void parallel_moves(std::vector<Move>& moves);
	void emit_move(const Move& move);

	// ---- emit_values.cpp
	void emit_inst(uint32_t inst);
	void emit_copy(const lowir::Instruction& inst);
	void emit_addr(const lowir::Instruction& inst);
	void emit_load(const lowir::Instruction& inst);
	void emit_store(const lowir::Instruction& inst);
	void emit_index(const lowir::Instruction& inst);
	void emit_unary(const lowir::Instruction& inst);
	void emit_binary(const lowir::Instruction& inst);
	void emit_float_binary(const lowir::Instruction& inst);
	void emit_divide(const lowir::Instruction& inst);
	DivideForm divide_form(const lowir::Instruction& inst, int64_t& divisor) const;
	void emit_divide_unsigned_shift(const lowir::Instruction& inst, uint64_t divisor);
	bool word_divide_hardware(const lowir::Instruction& inst) const;
	void emit_divide_hardware(const lowir::Instruction& inst);
	Reg divide_dividend(const lowir::Instruction& inst);
	void emit_divide_constant(const lowir::Instruction& inst, DivideForm form, int64_t divisor);
	void emit_signed_shift_divide(Reg x, Reg d, int64_t divisor, bool remainder);
	void emit_exact_divide(Reg x, Reg d, int64_t divisor);
	Reg emit_magic_remainder(Reg x, Reg q, int64_t divisor);
	Reg emit_unsigned_magic_divide(Reg x, int64_t divisor, bool remainder);
	Reg emit_signed_magic_divide(Reg x, int64_t divisor, bool remainder);
	Reg emit_word_magic_divide(Reg x, int64_t divisor, bool remainder, bool unsigned_op);
	void emit_shift(const lowir::Instruction& inst);
	bool word_shift(const lowir::Instruction& inst) const;
	void emit_compare(const lowir::Instruction& inst);
	void emit_select(const lowir::Instruction& inst);
	void emit_float_select(const lowir::Instruction& inst);
	Cond select_condition(lowir::Value cond, bool& known, bool& taken);
	void emit_count(const lowir::Instruction& inst, Cond cc);
	int count_step(const lowir::Instruction& add, lowir::Value base) const;
	void absorb_count(const lowir::Instruction& select, uint32_t block);
	void emit_convert(const lowir::Instruction& inst);
	void emit_vector(const lowir::Instruction& inst);
	void emit_vector_two_operand(const lowir::Instruction& inst);
	void emit_vector_from_scalar(const lowir::Instruction& inst);
	bool low_lane_only(const lowir::Instruction& inst) const;
	void emit_vector_to_scalar(const lowir::Instruction& inst);
	Operand vector_register(lowir::Value value, Reg scratch);
	void emit_int_convert(const lowir::Instruction& inst);
	void emit_atomic(const lowir::Instruction& inst);
	void emit_bulk(const lowir::Instruction& inst);
	bool emit_fixed_memcpy(const lowir::Instruction& inst, lowir::Value callee, const lowir::Signature& signature,
		const CallLayout& layout);
	uint32_t fixed_memcpy_bytes(
		const lowir::Instruction& inst, lowir::Value callee, const lowir::Signature& signature) const;
	uint32_t unused_fixed_memcpy_bytes(const lowir::Instruction& inst) const;
	bool emit_unused_fixed_memcpy(const lowir::Instruction& inst);
	void emit_wide(const lowir::Instruction& inst);
	void normalize(Reg reg, lowir::TypeKind type);
	uint32_t read_registers(const lowir::Instruction& inst, unsigned depth) const;
	Reg evict_for(const lowir::Instruction& inst, uint32_t exclude);
	Reg result_reg(const lowir::Instruction& inst, Reg prefer0 = kNoReg, Reg prefer1 = kNoReg, uint32_t exclude = 0);
	void finish_result(const lowir::Instruction& inst, Reg reg);
	void store_result_memory(const lowir::Instruction& inst, const Operand& src, lowir::TypeKind type);
	Operand memory_result(const lowir::Instruction& inst);
	Reg dying_reg(lowir::Value value) const;

	// ---- emit_calls.cpp
	void emit_entry();
	void fold_entry_extensions(size_t first);
	void narrow_params_observed(std::vector<uint8_t>& observed);
	bool small_mask(const lowir::Instruction& inst) const;
	void stage_call_arguments(const lowir::Instruction& inst, const lowir::Signature* sig,
		const lowir::Parameter* params, const CallLayout& layout, uint32_t& arg_mask,
		std::vector<std::pair<Reg, uint32_t>>& late, uint32_t& late_mask, uint32_t& narrow_mask);
	void finish_call_arguments(bool scratch_target);
	void store_call_result(const CallLayout& layout, const Operand& home);
	void emit_call(uint32_t inst_id);
	uint32_t halved_eightbytes(lowir::Value object, const lowir::Instruction& reader) const;
	Reg stored_xmm(const Operand& home, uint32_t bytes) const;
	void emit_return(const lowir::Instruction& inst);
	void emit_va_start(const lowir::Instruction& inst);
	void emit_va_arg_object(const lowir::Instruction& inst, uint8_t classes, const Operand& list);
	void classify_signature(const lowir::Signature& sig, CallLayout& layout);
	uint8_t argument_classes(uint32_t inst, uint32_t argument, const lowir::Signature* sig) const;
	void classify_arguments(uint32_t inst, const lowir::Signature* sig, CallLayout& layout);
	const CallLayout& emission_layout(uint32_t inst, const lowir::Signature* sig, bool typed);

	// ---- emit_control.cpp
	void emit_blocks();
	// ---- loop_layout.cpp
	bool small_table_scan(uint32_t first, uint32_t end) const;
	bool counter_test(lowir::Value condition, const std::vector<uint32_t>& mark, uint32_t epoch, uint32_t header) const;
	void mark_loop_blocks();
	void emit_block(uint32_t block);
	void enter_block(uint32_t block);
	void retain_parameters(uint32_t block);
	Reg incoming_reg(uint32_t param) const;
	void emit_terminator(uint32_t inst);
	void emit_branch(const lowir::Instruction& inst);
	void emit_resume(uint32_t site);
	void emit_switch(const lowir::Instruction& inst);
	bool emit_clustered_switch(
		const lowir::Instruction& inst, const Operand& selector, lowir::TypeKind kind, uint32_t fallback);
	void emit_switch_tests(uint32_t tree, uint32_t first, uint32_t past, int64_t lo, int64_t hi,
		bool outside_window = false, bool compared = false);
	void emit_compare_jump(const lowir::Instruction& compare, uint32_t on_true, uint32_t on_false);
	Cond emit_and_test(const lowir::Instruction& conj, bool set);
	Cond compare_flags(const lowir::Instruction& compare);
	void emit_edge_transfers(uint32_t from, uint32_t to);
	uint32_t edge_target(lowir::BlockId to);
	void emit_edge_blocks(uint32_t from);
	void emit_eh(uint32_t id);

	// ---- host_eh.cpp: adapt shared region facts to native frame/pad emission.
	void analyze_host_eh();
	int64_t eh_entry_selector(uint32_t block) const;
	void hoist_latch_transfers();
	bool eh_entry_edge(uint32_t block) const;
	bool eh_selects(uint32_t block, uint32_t index) const;
	void emit_landing_pad(uint32_t block);

	// ---- branch_layout.cpp
	// Returns the instructions left in the blocks.
	uint32_t layout_branches();

	// ---- MIR construction
	Inst& emit(Op op, lowir::TypeKind type = lowir::TypeKind::Void);
	Inst& emit1(Op op, lowir::TypeKind type, const Operand& a);
	Inst& emit2(Op op, lowir::TypeKind type, const Operand& a, const Operand& b);
	Inst& emit3(Op op, lowir::TypeKind type, const Operand& a, const Operand& b, const Operand& c);
	void begin_mir_block(lowir::NameId name, uint32_t edge_from, uint32_t edge_to);
	void end_mir_block();

	const lowir::Program& program_;
	SelectStats& stats_;
	Target assembly_target_ = Target::Linux;
	bool static_elf_tls_=false;
};

} // namespace native
