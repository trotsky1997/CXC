#include "native/select/function_selector.h"
#include "native/select/for_each_inst.h"

#include <algorithm>

#include "native/backend_error.h"
#include "native/runtime/eh_record.h"
#include "native/select/frame_layout.h"
#include "native/select/mir_cleanup.h"
#include "native/select/operand_roles.h"
#include "support/internal_error.h"
#include "machine/switch_plan.h"

// Control flow: the block driver, terminators (with compare/branch
// fusion), phi values as parallel transfers on their incoming edges (a
// conditional terminator's edge into a phi block gets its own MIR block so
// an untaken successor's copies never execute), the EH handler stack and
// the per-function driver.
namespace native {

using lowir::ComparePredicate;
using lowir::Instruction;
using lowir::kNoId;
using lowir::Opcode;
using lowir::Type;
using lowir::TypeKind;
using lowir::Value;
using lowir::ValueKind;

namespace {

bool conditional(const Instruction& term)
{
	return term.op == Opcode::Branch || term.op == Opcode::Switch;
}

// Whether a call of `callee` may return a second time (C 7.13: setjmp and
// its kin): what the frame held at the jump is read after that return,
// whatever the paths from the first return say.
bool returns_twice(const lowir::Program& program, Value callee)
{
	if (callee.kind != ValueKind::Symbol)
		return false;
	const auto kind = program.nonlocal_function(callee.index);
	return kind == lowir::NonlocalFunction::Setjmp || kind == lowir::NonlocalFunction::ReturnsTwice;
}

} // namespace

void FunctionSelector::select(lowir::SymbolId symbol, Function& out, uint32_t extra_preserved_gprs)
{
	reset(symbol, out);
	out.word_bytes = static_cast<uint8_t>(stack_word());
	used_callee_saved_ |= extra_preserved_gprs;
	out.wide_bulk = !i386_ && level_ >= 1;
	out.cold = (program_.symbols[symbol].metadata.flags & lowir::SF_COLD) != 0;
	out.align_loops = level_ >= 2 && !out.cold && !code16gcc_;
	classify_signature(*signature_, entry_layout_);
	excluded_ = 0;
	build_cfg();
	if (eh_model_ == EhModel::Host)
		analyze_host_eh();
	analyze_slots();
	resolve_aliases();
	find_scaled_offsets();
	find_wide_parts();
	count_uses();
	eliminate_dead();
	place_uses();
	find_addresses();
	find_folds();
	find_rmw();
	find_high_products();
	find_byte_booleans();
	extend_lifetimes();
	compute_clobbers();
	for (uint32_t b = 0; b < blocks_.size(); ++b)
		if (blocks_[b].reachable)
			prepass_block(b);
	// Without a frame pointer (finish_frame decides it from the code: no
	// instruction moves RSP), RBP holds values: fixed call argument areas
	// aligned through 16 fit in the reserved frame. Dynamic stack allocation,
	// variadic areas, i128 floating conversions and over-aligned calls still
	// require the frame pointer.
	// Local objects aligned beyond 16 are addressed from R12, reserved for
	// the function (Function::aligned_base); the frame pointer stays.
	for (uint32_t s = 0; s < body_->slots.size(); ++s)
	{
		const Type type = body_->slots[s].type;
		if (slot_state_[s] == SS_NORMAL && type.is_object() && value_align(type) > 16 &&
			value_align(type) > out.aligned_base)
			out.aligned_base = value_align(type);
	}
	excluded_ |= reserved_gprs(out);
	rbp_free_ = !i386_ && level_ >= 1 && eh_model_ == EhModel::Host &&
		signature_->boundary.arity != ir_model::CAM_VARIADIC && out.aligned_base == 0 && !frame_addressed_;
	// (Neither question arises at O0.)
	if (level_ >= 1)
		for_each_inst([&](uint32_t id, uint32_t) {
			const lowir::Instruction& inst = body_->instructions[id];
			if (marks_[id] & IM_DEAD)
				return;
			if (inst.op == Opcode::Call && returns_twice(program_, resolve(inst.ops[0])))
				returns_twice_ = true;
			if (!rbp_free_)
				return;
			if (lowir::is_stack_instruction(inst.op) || inst.op == Opcode::VaStart || inst.op == Opcode::VaArg)
				rbp_free_ = false;
			else if (inst.op == Opcode::Convert &&
				(inst.type.kind() == TypeKind::I128 || lowir::convert_source_type(inst).kind() == TypeKind::I128) &&
				static_cast<lowir::ConvertOp>(inst.sub) != lowir::ConvertOp::SExt &&
				static_cast<lowir::ConvertOp>(inst.sub) != lowir::ConvertOp::ZExt &&
				static_cast<lowir::ConvertOp>(inst.sub) != lowir::ConvertOp::Trunc)
				rbp_free_ = false;
			else if (inst.op == Opcode::Call)
			{
				const lowir::Signature* sig = program_.call_boundary(inst);
				if (sig == nullptr)
					return;
				const CallLayout& layout = emission_layout(id, sig, false);
				rbp_free_ = layout.stack_align <= 16;
			}
		});
	allocate_globals();
	layout_slots();
	emit_blocks();
	if (level_ >= 1 && precise_globals_)
		hoist_latch_transfers();
	for (const lowir::CodeLabel& label : body_->code_labels)
		out.code_labels.push_back(lowir::CodeLabel{ label.symbol, blocks_[layout_of_[label.block]].mir });
	if (level_ >= 2)
		mark_loop_blocks();
	finish_frame();
	if (level_ >= 1 && body_->code_labels.empty())
	{
		merge_constant_stores(out);
		forward_return_slots(out);
		forward_home_reloads(out);
		fuse_copies_into_lea(out);
		fuse_adds_and_extensions(out);
		drop_redundant_tests(out);
		drop_redundant_copies(out);
		fold_call_targets(out);
		drop_redundant_constants(out);
		hoist_zeroes(out);
		forward_float_homes(out);
		// A folded frame displacement can lie outside its source object
		// while its dynamic index still addresses that object. Passes
		// that recover objects from displacements alone cannot prove
		// privacy in such a frame.
		if (!frame_pinned_)
		{
			if (!i386_)
				forward_frame_copies(out, frame_objects_);
			stats_.dead_frame_stores += drop_dead_frame_stores(out, frame_objects_);
		}
		if (!i386_)
			drop_unused_frame(out);
		if (!frame_pinned_)
		{
			const uint32_t shared = returns_twice_ ? 0 : share_frame_objects(out, frame_objects_);
			stats_.shared_frame_objects += shared;
			stats_.ordered_frames += order_frame(out, frame_objects_, shared != 0) ? 1 : 0;
		}
	}
	if (level_ >= 1 && !body_->code_labels.empty())
	{
		// Keep addressed entries in place. Reload forwarding uses every
		// declared indirect edge; other rewrites here stay within a block.
		merge_constant_stores(out);
		fuse_copies_into_lea(out);
		forward_home_reloads(out);
		drop_redundant_tests(out);
		drop_redundant_copies(out);
		fold_call_targets(out);
		drop_redundant_constants(out);
		hoist_zeroes(out);
		forward_float_homes(out);
		// The frame's order reads no edges: its most used objects move
		// nearest the frame register here too.
		if (!frame_pinned_)
		{
			if (!i386_)
				forward_frame_copies(out, frame_objects_);
			stats_.ordered_frames += order_frame(out, frame_objects_, false) ? 1 : 0;
		}
	}
	if (level_ >= 2 && !i386_)
		narrow_variable_divides(out);
	const uint32_t mir_instructions = level_ >= 1 ? layout_branches() : static_cast<uint32_t>(out.insts.size());
	if (level_ >= 1)
		narrow_unread_halves(out);
	++stats_.functions;
	stats_.lowir_instructions += body_->instructions.size();
	stats_.mir_instructions += mir_instructions;
}

namespace {

// The transfers of values spilled around loops on the edge from -> to.
std::pair<std::vector<SplitMove>::const_iterator, std::vector<SplitMove>::const_iterator> split_transfers(
	const std::vector<SplitMove>& moves, uint32_t from, uint32_t to)
{
	SplitMove key;
	key.from = from;
	key.to = to;
	return std::equal_range(moves.begin(), moves.end(), key,
		[](const SplitMove& a, const SplitMove& b) { return a.from != b.from ? a.from < b.from : a.to < b.to; });
}

bool split_edge(const std::vector<SplitMove>& moves, uint32_t from, uint32_t to)
{
	if (moves.empty())
		return false;
	const auto range = split_transfers(moves, from, to);
	return range.first != range.second;
}

} // namespace

// ---------------------------------------------------------------------------
// Blocks

void FunctionSelector::emit_blocks()
{
	const lowir::FunctionBody& body = *body_;
	const bool entry_loops = !blocks_.empty() && blocks_[0].preds != 0;
	uint32_t next = entry_loops ? 1 : 0;
	edge_first_.assign(blocks_.size() + 1, 0);
	edge_mir_.assign(blocks_.size(), kNoId);
	for (uint32_t b = 0; b < blocks_.size(); ++b)
	{
		edge_first_[b] = static_cast<uint32_t>(edges_.size());
		edge_first_[b + 1] = static_cast<uint32_t>(edges_.size());
		if (!blocks_[b].reachable)
			continue;
		// A host landing's pad (when a call names it) and selector block
		// precede its landing block.
		if (eh_model_ == EhModel::Host && eh_.eh_landing_index_[b] != kNoId)
		{
			EhLanding& landing = out_->eh.landings[eh_.eh_landing_index_[b]];
			if (eh_.eh_live_[b] == 2)
				landing.pad = pad_mir_[b] = next++;
			if (eh_selects(b, eh_.eh_landing_index_[b]))
				landing.select = select_mir_[b] = next++;
		}
		blocks_[b].mir = next++;
		const lowir::Block& block = body.blocks[blocks_[b].id];
		if (block.last == kNoId || !conditional(body.instructions[block.last]))
			continue;
		for (uint32_t k = succ_first_[b]; k < succ_first_[b + 1]; ++k)
		{
			const uint32_t s = succs_[k];
			if (!blocks_[s].has_phi && !eh_entry_edge(s) && !split_edge(split_moves_, b, s))
				continue;
			EdgeBlock edge;
			edge.from = b;
			edge.to = s;
			edge.mir = next++;
			edges_.push_back(edge);
			++stats_.edge_blocks;
		}
		edge_first_[b + 1] = static_cast<uint32_t>(edges_.size());
	}
	switches_.extra_mir = next;
	switches_.trees.clear();
	switches_.nodes.clear();
	if (entry_loops)
	{
		enter_block(0);
		position_ = -1;
		begin_mir_block(0, lowir::own_name(body.blocks[blocks_[0].id]), lowir::own_name(body.blocks[blocks_[0].id]));
		emit_entry();
		emit1(Op::Jmp, TypeKind::Void, Operand::make_label(blocks_[0].mir));
		end_mir_block();
	}
	for (uint32_t b = 0; b < blocks_.size(); ++b)
		if (blocks_[b].reachable)
			emit_block(b);
	// The switch trees' deferred subtrees (each may defer more).
	for (size_t k = 0; k < switches_.nodes.size(); ++k)
	{
		const SwitchNode node = switches_.nodes[k];
		begin_mir_block(0, kNoId, kNoId);
		if (out_->blocks.size() - 1 != node.mir)
			throw InternalError("switch subtree block out of order");
		location_ = switches_.trees[node.tree].location;
		emit_switch_tests(node.tree, node.first, node.past, node.lo, node.hi, node.outside_window);
		end_mir_block();
	}
	for (const std::pair<uint32_t, Reg>& cleared : split_homes_.cleared)
		temps_[cleared.first].greg = cleared.second;
	split_homes_.cleared.clear();
}

// Block entry: no block-local value survives an edge; the cross-block
// values whose hulls overlap the block are bound to their registers.
void FunctionSelector::enter_block(uint32_t b)
{
	block_ = b;
	for (unsigned r = 0; r < 32; ++r)
		if (owner_[r] != kNoId)
			release(static_cast<Reg>(r));
	// Values homed in this block (plan_homes) are read from their homes.
	for (const std::pair<uint32_t, Reg>& cleared : split_homes_.cleared)
		temps_[cleared.first].greg = cleared.second;
	split_homes_.cleared.clear();
	if (!split_homes_.temps.empty())
		for (uint32_t k = split_homes_.first[b]; k < split_homes_.first[b + 1]; ++k)
		{
			const uint32_t temp = split_homes_.temps[k];
			split_homes_.cleared.push_back(std::make_pair(temp, temps_[temp].greg));
			temps_[temp].greg = kNoReg;
		}
	occupied_ = 0;
	written_ = 0;
	pinned_ = reserved_.empty() || precise_globals_ ? 0 : reserved_[b];
	exit_block_ = succ_first_[b] == succ_first_[b + 1];
	block_gregs_ = 0;
	if (precise_globals_)
	{
		// O1+: the values live into the block are bound; each is freed
		// after its last use here unless it leaves the block live.
		for (uint32_t k = block_globals_first_[b]; k < block_globals_first_[b + 1]; ++k)
		{
			const GlobalEntry& entry = block_entries_[k];
			TempInfo& t = temps_[entry.temp];
			t.block_last = entry.release;
			if (entry.live_in)
			{
				bind(entry.temp, t.greg);
				block_gregs_ |= 1u << t.greg;
			}
		}
	}
	else if (pinned_ != 0)
	{
		for (uint32_t k = block_globals_first_[b]; k < block_globals_first_[b + 1]; ++k)
			bind(block_globals_[k], temps_[block_globals_[k]].greg);
		if (exit_block_)
			note_hull_last_uses(b);
	}
	retain_parameters(b);
	written_ = 0;
}

// A parameter with a frame home is read from its incoming register in a
// block whose every predecessor (all emitted earlier) left that register
// intact, up to its last use in the block, when nothing clobbers the
// register before then.
void FunctionSelector::retain_parameters(uint32_t b)
{
	const uint32_t params = body_->parameter_count < 32 ? body_->parameter_count : 32;
	if (b == 0)
	{
		avail_in_ = 0;
		for (uint32_t p = 0; p < params; ++p)
			if ((temps_[p].flags & TF_GLOBAL) && temps_[p].greg == kNoReg && incoming_reg(p) != kNoReg &&
				temps_[p].cls == VClass::Gpr)
				avail_in_ |= 1u << p;
		return;
	}
	avail_in_ = 0;
	if (blocks_[b].handler || preds_first_.empty() || preds_first_[b] == preds_first_[b + 1])
		return;
	avail_in_ = ~0u;
	for (uint32_t k = preds_first_[b]; k < preds_first_[b + 1]; ++k)
	{
		const uint32_t q = preds_[k];
		avail_in_ &= emitted_[q] ? avail_out_[q] : 0;
	}
	for (uint32_t p = 0; p < params; ++p)
	{
		// (A value homed only in some blocks is in its register elsewhere.)
		if (!(avail_in_ & (1u << p)) || temps_[p].greg != kNoReg)
			continue;
		const Reg reg = incoming_reg(p);
		const size_t at = static_cast<size_t>(b) * 6 + arg_gpr_slot(reg);
		if (param_last_[at] < 0 || ((occupied_ | pinned_) & (1u << reg)) ||
			(precise_globals_ && (block_def_gregs_[b] & (1u << reg))))
			continue;
		temps_[p].block_last = param_last_[at];
		bind(p, reg);
	}
}

void FunctionSelector::emit_block(uint32_t b)
{
	const lowir::FunctionBody& body = *body_;
	enter_block(b);
	if (eh_model_ == EhModel::Host && eh_.eh_landing_index_[b] != kNoId)
		emit_landing_pad(b);
	begin_mir_block(lowir::own_name(body.blocks[blocks_[b].id]), kNoId, kNoId);
	location_ = 0;
	position_ = -1;
	if (b == 0 && blocks_[0].preds == 0)
		emit_entry();
	const size_t before = out_->blocks.size();
	const BlockInfo& block = blocks_[b];
	for (uint32_t k = block.first; k < block.first + block.count; ++k)
		emit_inst(block_insts_[k]);
	if (out_->blocks.size() == before)
		end_mir_block();
	uint32_t intact = avail_in_;
	written_ |= precise_globals_ ? block_gregs_ : pinned_;
	for (uint32_t p = 0; p < body.parameter_count && p < 32; ++p)
		if ((intact & (1u << p)) && (written_ & (1u << incoming_reg(p))))
			intact &= ~(1u << p);
	avail_out_[b] = intact;
	emitted_[b] = 1;
}

// The MIR block a conditional terminator of the current block jumps to for
// LowIR successor `to`: its edge block when `to` has phis or is a host
// catch-all-first landing.
uint32_t FunctionSelector::edge_target(lowir::BlockId to)
{
	const uint32_t s = layout_of_[to];
	return blocks_[s].has_phi || eh_entry_edge(s) || split_edge(split_moves_, block_, s) ? edge_mir_[s]
																						 : blocks_[s].mir;
}

void FunctionSelector::emit_edge_transfers(uint32_t from, uint32_t to)
{
	const lowir::FunctionBody& body = *body_;
	const lowir::BlockId from_id = blocks_[from].id;
	moves_.clear();
	for (lowir::InstId i = body.blocks[blocks_[to].id].first; i != kNoId; i = body.instructions[i].next)
	{
		const Instruction& phi = body.instructions[i];
		if (phi.op != Opcode::Phi)
			break;
		if (!live(i) || (temps_[phi.result].flags & TF_DEAD))
			continue;
		const Value value = resolve(phi_inputs_.incoming(body, i, from_id));
		if (value.kind == ValueKind::None)
			continue;
		Move move;
		const Reg greg = temps_[phi.result].greg;
		move.dst = greg != kNoReg ? Operand::make_reg(greg) : frame_home_operand(home_of(phi.result));
		move.type = phi.type.is_pointer() ? TypeKind::Ptr : phi.type.kind();
		switch (value.kind)
		{
		case ValueKind::Integer:
		case ValueKind::Float:
			move.src = imm_for(value, phi.type);
			break;
		case ValueKind::Temp:
			move.src = temp_location(value.index);
			// The home of a value an elided extension stands for holds it
			// at its own, narrower width.
			if (move.src.kind == OperandKind::Mem && temps_[value.index].cls == VClass::Gpr &&
				value_bytes(body.temps[value.index].type) < value_bytes(phi.type))
				move.src_type = body.temps[value.index].type.kind();
			break;
		case ValueKind::Slot:
			move.src = frame_home_operand(slot_offset_[value.index]);
			move.address = true;
			break;
		case ValueKind::Symbol:
			move.src = symbol_operand(value.index, 0);
			break;
		default:
			continue;
		}
		if (move.dst.kind == OperandKind::Reg)
			written_ |= 1u << move.dst.reg;
		moves_.push_back(move);
	}
	// Values spilled around loops: stored entering them, reloaded leaving.
	// A phi of `to` that sets the register a reload would fill holds its
	// value there instead: the register's old value is dead on the edge,
	// and the two moves would write one register.
	if (!split_moves_.empty())
	{
		const size_t phis = moves_.size();
		const auto range = split_transfers(split_moves_, from, to);
		for (auto it = range.first; it != range.second; ++it)
		{
			bool set = false;
			for (size_t m = 0; m < phis && !it->store; ++m)
				set = set || (moves_[m].dst.kind == OperandKind::Reg && moves_[m].dst.reg == it->reg);
			if (set)
				continue;
			const lowir::Type type = body.temps[it->temp].type;
			const Operand reg = Operand::make_reg(it->reg);
			const Operand home = frame_home_operand(home_of(it->temp));
			Move move;
			move.dst = it->store ? home : reg;
			move.src = it->store ? reg : home;
			move.type = type.is_pointer() ? TypeKind::Ptr : type.kind();
			if (!it->store)
				written_ |= 1u << reg.reg;
			moves_.push_back(move);
		}
	}
	parallel_moves(moves_);
}

void FunctionSelector::emit_edge_blocks(uint32_t from)
{
	const lowir::FunctionBody& body = *body_;
	for (uint32_t k = edge_first_[from]; k < edge_first_[from + 1]; ++k)
	{
		const EdgeBlock edge = edges_[k];
		begin_mir_block(
			0, lowir::own_name(body.blocks[blocks_[from].id]), lowir::own_name(body.blocks[blocks_[edge.to].id]));
		// Host EH: an edge into a catch-all-first landing, as a jump.
		if (eh_entry_edge(edge.to))
		{
			Inst& clause = emit1(Op::CatchAll, TypeKind::Void, Operand::make_frame(out_->eh.slot + 8));
			clause.aux = static_cast<uint32_t>(eh_entry_selector(edge.to));
		}
		if (blocks_[edge.to].has_phi || split_edge(split_moves_, from, edge.to))
			emit_edge_transfers(from, edge.to);
		emit1(Op::Jmp, TypeKind::Void, Operand::make_label(blocks_[edge.to].mir));
		end_mir_block();
	}
}

namespace {

// The most transfers a loop's back edge gives to its test's block.
const uint32_t kLatchTransfers = 4;

bool frame_operand(const Operand& op)
{
	return op.kind == OperandKind::Mem && (op.reg == kFrame || op.index == kFrame || op.reg == RSP);
}

// An edge transfer that writes only its register destination and cannot
// fault on another path: a move, an address, an extension, or a load of a
// frame home.
bool hoistable_move(const Inst& inst)
{
	switch (inst.op)
	{
	case Op::Mov:
	case Op::Lea:
	case Op::Movzx:
	case Op::Sext:
		break;
	case Op::Load:
		if (!frame_operand(inst.ops[1]))
			return false;
		break;
	case Op::Zext:
		if (inst.type == TypeKind::I1)
			return false;
		break;
	default:
		return false;
	}
	if (inst.nops != 2 || inst.ops[0].kind != OperandKind::Reg || inst.ops[0].reg >= 32)
		return false;
	return inst.ops[1].kind != OperandKind::Mem || inst.op == Op::Load || inst.op == Op::Lea;
}

} // namespace

// O1+: a loop block that ends in a test and repeats the loop through an
// edge block of transfers (the counter's next value moved to its register)
// runs the transfers at the test instead. The edge block is then a jump
// alone, which branch layout threads away: the conditional branch itself
// repeats the loop, where each pass took it not taken, the transfers and a
// jump. Nothing the other successor reads (or its own edge block, before the
// block's phis are set) is in a register the transfers write; they run once
// more, on the way out.
void FunctionSelector::hoist_latch_transfers()
{
	if (edges_.empty())
		return;
	loop_depths();
	const lowir::FunctionBody& body = *body_;
	Function& f = *out_;
	auto reads = [](const Inst& inst) {
		uint32_t read = 0;
		// (A transfer's register destination is written, not read.)
		for (unsigned k = hoistable_move(inst) ? 1 : 0; k < inst.nops; ++k)
		{
			const Operand& op = inst.ops[k];
			if (op.kind == OperandKind::Reg && op.reg < 32)
				read |= 1u << op.reg;
			else if (op.kind == OperandKind::Mem)
			{
				if (op.reg < 32)
					read |= 1u << op.reg;
				if (op.index != kNoReg && op.index < 32)
					read |= 1u << op.index;
			}
		}
		return read;
	};
	for (uint32_t b = 0; b < blocks_.size(); ++b)
	{
		const uint32_t count = edge_first_[b + 1] - edge_first_[b];
		const lowir::Block& block = body.blocks[blocks_[b].id];
		if (!blocks_[b].reachable || count == 0 || count > 2 || block.last == kNoId ||
			body.instructions[block.last].op != Opcode::Branch || succ_first_[b + 1] - succ_first_[b] != 2)
			continue;
		// The edge back to a block of a loop this block is in, and the other
		// successor's edge block, if it has one.
		auto closes = [&](const EdgeBlock& e) {
			return e.to <= b && ra_depth_[e.to] != 0 && ra_depth_[b] >= ra_depth_[e.to] && !eh_entry_edge(e.to) &&
				blocks_[e.to].has_phi && !split_edge(split_moves_, b, e.to);
		};
		const EdgeBlock* edges = &edges_[edge_first_[b]];
		const uint32_t back = closes(edges[0]) ? 0 : 1;
		if (back == count || !closes(edges[back]))
			continue;
		const EdgeBlock edge = edges[back];
		const uint32_t s0 = succs_[succ_first_[b]], s1 = succs_[succ_first_[b] + 1];
		const uint32_t other = s0 == edge.to ? s1 : s0;
		if (other == edge.to || edges[0].mir == 0 ||
			(count == 2 && (edges[1 - back].to != other || eh_entry_edge(other))))
			continue;
		Block& from = f.blocks[edges[0].mir - 1];
		Block& into = f.blocks[edge.mir];
		Block* aside = count == 2 ? &f.blocks[edges[1 - back].mir] : nullptr;
		// (The blocks' instructions lie one after the other, as emitted.)
		const Block& second = f.blocks[edges[count - 1].mir];
		if (from.first + from.count != f.blocks[edges[0].mir].first ||
			(count == 2 && f.blocks[edges[0].mir].first + f.blocks[edges[0].mir].count != second.first) ||
			into.count < 2 || into.count > kLatchTransfers + 1 || f.insts[into.first + into.count - 1].op != Op::Jmp)
			continue;
		const uint32_t moves = into.count - 1;
		uint32_t written = 0;
		bool ok = true, framed_moves = false, constant = false;
		for (uint32_t i = into.first; i < into.first + moves && ok; ++i)
		{
			const Inst& inst = f.insts[i];
			ok = hoistable_move(inst);
			if (ok)
			{
				written |= 1u << inst.ops[0].reg;
				framed_moves = framed_moves || frame_operand(inst.ops[1]);
				constant = constant || inst.ops[1].kind == OperandKind::Imm;
			}
		}
		if (!ok)
			continue;
		// What the other successor reads on entry: what its own edge block
		// reads, the values live into it (but a phi its edge block sets: one
		// that shares its register with its source is set by no move, and
		// is the source still), the values homed in it, and each parameter
		// this block leaves in its incoming register (retain_parameters).
		uint32_t live = 0, set = 0;
		if (aside != nullptr)
			for (uint32_t i = aside->first; i < aside->first + aside->count; ++i)
			{
				live |= reads(f.insts[i]);
				if (hoistable_move(f.insts[i]))
					set |= 1u << f.insts[i].ops[0].reg;
			}
		for (uint32_t k = block_globals_first_[other]; k < block_globals_first_[other + 1]; ++k)
		{
			const TempInfo& t = temps_[block_entries_[k].temp];
			if (block_entries_[k].live_in && t.greg != kNoReg &&
				!(t.block == other && t.def < 0 && (set & (1u << t.greg))))
				live |= 1u << t.greg;
		}
		if (!split_homes_.temps.empty())
			for (uint32_t k = split_homes_.first[other]; k < split_homes_.first[other + 1]; ++k)
				if (temps_[split_homes_.temps[k]].greg != kNoReg)
					live |= 1u << temps_[split_homes_.temps[k]].greg;
		for (uint32_t p = 0; p < body.parameter_count && p < 32; ++p)
			if ((avail_out_[b] & (1u << p)) && incoming_reg(p) != kNoReg)
				live |= 1u << incoming_reg(p);
		if (written & live)
			continue;
		// The trailing branches and the compare that sets their flags: the
		// transfers go before the compare where it reads no register they
		// write (the compare and its branch stay one after the other).
		uint32_t j = from.first + from.count;
		while (j > from.first && (f.insts[j - 1].op == Op::Jcc || f.insts[j - 1].op == Op::Jmp))
			--j;
		if (j == from.first + from.count || j == from.first)
			continue;
		const Inst& setter = f.insts[j - 1];
		if (setter.op != Op::Cmp && setter.op != Op::Test && setter.op != Op::Bt && setter.op != Op::FCmp)
			continue;
		uint32_t read = 0;
		for (unsigned k = 0; k < setter.nops; ++k)
		{
			const Operand& op = setter.ops[k];
			if (op.kind == OperandKind::Reg && op.reg < 32)
				read |= 1u << op.reg;
			else if (op.kind == OperandKind::Mem)
			{
				if (op.reg < 32)
					read |= 1u << op.reg;
				if (op.index != kNoReg && op.index < 32)
					read |= 1u << op.index;
			}
		}
		// (Where it reads one, they go after it: a move leaves the flags as
		// they are. A constant does not qualify, since clearing a register
		// may write them.)
		if ((read & written) && constant)
			continue;
		if (!(read & written))
			--j;
		// A frame home read where the block reads no frame (shrink-wrapping
		// would then have to set the frame up before it).
		if (framed_moves)
		{
			bool framed = false;
			for (uint32_t i = from.first; i < from.first + from.count && !framed; ++i)
			{
				const Inst& inst = f.insts[i];
				framed = inst.op == Op::Call;
				for (unsigned k = 0; k < inst.nops && !framed; ++k)
					framed = frame_operand(inst.ops[k]);
			}
			if (!framed)
				continue;
		}
		std::rotate(f.insts.begin() + j, f.insts.begin() + into.first, f.insts.begin() + into.first + moves);
		// (The other edge block, when it lies between, moved down with the
		// block's branches.)
		if (aside != nullptr && aside->first < into.first)
			aside->first += moves;
		from.count += moves;
		into.first += moves;
		into.count = 1;
	}
}

// ---------------------------------------------------------------------------
// Terminators

void FunctionSelector::emit_terminator(uint32_t id)
{
	const Instruction& inst = body_->instructions[id];
	switch (inst.op)
	{
	case Opcode::IndirectJump:
	{
		// (A target loaded for this jump alone is read from memory, find_folds.)
		const Value target = resolve(inst.ops[0]);
		const bool folded = target.kind == ValueKind::Temp && (temps_[target.index].flags & TF_FOLDED) != 0;
		const Type pointer = Type::scalar(TypeKind::Ptr);
		Inst& jump = emit1(Op::IndirectJump, TypeKind::Ptr,
			folded ? rm_operand(target, pointer, select_scratch_) : reg_operand(target, pointer, select_scratch_));
		jump.aux = static_cast<uint32_t>(out_->jump_targets.size());
		jump.aux2 = inst.extra_count;
		for (uint32_t k = 0; k < inst.extra_count; ++k)
			out_->jump_targets.push_back(blocks_[layout_of_[body_->operands[inst.extra_first + k].index]].mir);
		break;
	}
	case Opcode::Jump:
	{
		// Host EH: a jump to a resume-only block resumes (host_eh.cpp).
		if (eh_model_ == EhModel::Host && eh_.eh_sites_[id] != 0)
		{
			emit_resume(eh_.eh_sites_[id]);
			break;
		}
		const uint32_t s = layout_of_[inst.ops[0].index];
		// Host EH: a jump into a catch-all-first landing (host_eh.cpp).
		if (eh_model_ == EhModel::Host)
			if (const int64_t entry = eh_entry_selector(s))
			{
				Inst& clause = emit1(Op::CatchAll, TypeKind::Void, Operand::make_frame(out_->eh.slot + 8));
				clause.aux = static_cast<uint32_t>(entry);
			}
		if (blocks_[s].has_phi || split_edge(split_moves_, block_, s))
			emit_edge_transfers(block_, s);
		emit1(Op::Jmp, TypeKind::Void, Operand::make_label(blocks_[s].mir));
		break;
	}
	case Opcode::Branch:
	case Opcode::Switch:
		for (uint32_t k = edge_first_[block_]; k < edge_first_[block_ + 1]; ++k)
			edge_mir_[edges_[k].to] = edges_[k].mir;
		if (inst.op == Opcode::Branch)
		{
			const size_t first = out_->insts.size();
			emit_branch(inst);
			const lowir::BranchPrediction prediction = static_cast<lowir::BranchPrediction>(inst.sub);
			if (prediction != lowir::BranchPrediction::None)
			{
				const uint32_t on_true = edge_target(inst.ops[1].index);
				const uint32_t on_false = edge_target(inst.ops[2].index);
				const uint32_t probability = prediction == lowir::BranchPrediction::Likely ? 999 : 1;
				for (size_t i = first; i < out_->insts.size(); ++i)
				{
					Inst& branch = out_->insts[i];
					if (branch.op != Op::Jcc)
						continue;
					if (branch.ops[0].symbol == on_true)
						branch.aux = probability;
					else if (branch.ops[0].symbol == on_false)
						branch.aux = 1000 - probability;
				}
			}
		}
		else
			emit_switch(inst);
		break;
	case Opcode::Return:
		emit_return(inst);
		break;
	case Opcode::Unreachable:
		emit(Op::Trap);
		break;
	case Opcode::Throw:
	{
		if (eh_model_ == EhModel::Host)
			throw BackendError("host EH: a throw instruction (host objects throw through the eh_throw runtime role)");
		const Type type = inst.type;
		if (!(type.is_integer() || type.is_pointer()) || type.kind() == TypeKind::I128)
			throw BackendError("throw of a non-integer payload is not supported");
		emit1(Op::Throw, type.kind(), rm_operand(inst.ops[0], type, select_scratch_));
		break;
	}
	case Opcode::Resume:
		// Host EH: a record left in the frame takes the exception at its
		// landing (its selector block, else its block: past the pad);
		// otherwise the resume terminal.
		emit_resume(eh_model_ == EhModel::Host ? eh_.eh_sites_[id] : 0);
		break;
	default:
		throw InternalError("unsupported instruction");
	}
	end_mir_block();
	emit_edge_blocks(block_);
}

// A resume: into the landing block site - 1 (its selector block, else its
// block: past the pad), or through the resume terminal (0, or a jump's
// kResumeTerminal).
void FunctionSelector::emit_resume(uint32_t site)
{
	if (site == 0 || site == kResumeTerminal)
	{
		emit(Op::Resume);
		return;
	}
	const uint32_t target = site - 1;
	emit1(Op::Jmp, TypeKind::Void,
		Operand::make_label(select_mir_[target] != kNoId ? select_mir_[target] : blocks_[target].mir));
}

void FunctionSelector::emit_branch(const Instruction& inst)
{
	const uint32_t on_true = edge_target(inst.ops[1].index);
	const uint32_t on_false = edge_target(inst.ops[2].index);
	const Value cond = resolve(inst.ops[0]);
	if (cond.kind == ValueKind::Temp && (temps_[cond.index].flags & (TF_FUSED | TF_TESTED)))
	{
		emit_compare_jump(body_->instructions[body_->temps[cond.index].def], on_true, on_false);
		return;
	}
	if (cond.kind == ValueKind::Integer)
	{
		const bool taken = (literal(cond).low | literal(cond).high) != 0;
		emit1(Op::Jmp, TypeKind::Void, Operand::make_label(taken ? on_true : on_false));
		return;
	}
	// (At the value's own type: a truncation may stand for a wider source.)
	const Type type = type_of(inst.ops[0].kind == ValueKind::Temp ? inst.ops[0] : cond);
	Operand c = rm_operand(cond, type, select_scratch_);
	if (c.kind == OperandKind::Symbol)
	{
		emit1(Op::Jmp, TypeKind::Void, Operand::make_label(on_true));
		return;
	}
	// A value whose definition never executes (temp_location): any bits.
	if (c.kind == OperandKind::Imm)
	{
		emit1(Op::Jmp, TypeKind::Void, Operand::make_label((c.imm | c.imm_high) != 0 ? on_true : on_false));
		return;
	}
	// An i128 condition is true when either half is nonzero.
	if (type.kind() == TypeKind::I128)
	{
		Inst& mir = emit3(Op::WideCmpBranch, TypeKind::I128, c, Operand::make_imm(0), Operand::make_label(on_true));
		mir.sub = static_cast<uint8_t>(ComparePredicate::Ne);
		mir.aux = on_false;
		return;
	}
	// A Boolean's byte (find_byte_booleans).
	const bool boolean = level_ >= 1 && cond.kind == ValueKind::Temp && known_boolean(cond.index);
	// (Two Booleans joined at full width, for a wider reader, are 0 or 1 there:
	// the join's own flags serve.)
	const bool joined = boolean && !byte_only_[cond.index] && body_->temps[cond.index].def != kNoId &&
		body_->instructions[body_->temps[cond.index].def].op == Opcode::Binary &&
		body_->temps[cond.index].type.kind() == TypeKind::I64;
	const bool step = type.kind() == TypeKind::I32 && c.kind == OperandKind::Reg && canonical_step(cond);
	const TypeKind tested = joined ? TypeKind::I64
		: boolean                  ? TypeKind::U8
		: type.is_pointer()        ? TypeKind::Ptr
		: step                     ? TypeKind::I64
								   : type.kind();
	emit2(Op::Cmp, tested, c, Operand::make_imm(0));
	Inst& jcc = emit1(Op::Jcc, TypeKind::Void, Operand::make_label(on_true));
	jcc.sub = CC_NE;
	emit1(Op::Jmp, TypeKind::Void, Operand::make_label(on_false));
}

// A tested `x & y` (find_folds): test x, y, or bt x, k for `x & (1 << k)`;
// the condition taking ZF or CF for `set` (nonzero) or its inverse.
Cond FunctionSelector::emit_and_test(const Instruction& conj, bool set)
{
	const Type type = conj.type;
	const TypeKind kind = type.is_pointer() ? TypeKind::Ptr : type.kind();
	Type test_type = type;
	Value x = resolve(conj.ops[0]), y = resolve(conj.ops[1]);
	bool folded_memory = false;
	// A promoted narrow load folded by fold_mask_load still reads its
	// original bytes: the mask was proved to ignore the promoted bits.
	for (Value v : { x, y })
		if (v.kind == ValueKind::Temp && (temps_[v.index].flags & TF_FOLDED))
		{
			test_type = body_->instructions[body_->temps[v.index].def].type;
			folded_memory = true;
		}
	// Two Booleans read in their bytes (find_byte_booleans).
	if (level_ >= 1 && conj.result != kNoId && byte_only_[conj.result])
		test_type = Type::scalar(TypeKind::U8);
	const auto tested = [&](Value v) { return v.kind == ValueKind::Temp && (temps_[v.index].flags & TF_TESTED); };
	if (tested(x))
		std::swap(x, y);
	Cond cond = set ? CC_NE : CC_E;
	if (tested(y))
	{
		// bt x, k: the bit number in a register or an immediate, x in a register.
		const Instruction& bit = body_->instructions[body_->temps[y.index].def];
		const Operand k = rm_operand(bit.ops[1], body_->temps[y.index].type, emit_scratch_);
		Operand a = rm_operand(x, type, select_scratch_);
		if (a.kind != OperandKind::Reg)
		{
			load_into(select_scratch_, a, kind);
			a = Operand::make_reg(select_scratch_);
		}
		Operand b = k;
		if (b.kind == OperandKind::Mem)
		{
			load_into(emit_scratch_, b, kind);
			b = Operand::make_reg(emit_scratch_);
		}
		emit2(Op::Bt, kind, a, b);
		cond = set ? CC_B : CC_AE;
	}
	else
	{
		Operand a = rm_operand(x, test_type, select_scratch_);
		Operand b = rm_operand(y, test_type, emit_scratch_);
		if (a.kind == OperandKind::Imm || (a.kind != OperandKind::Reg && b.kind == OperandKind::Reg))
			std::swap(a, b);
		if (a.kind == OperandKind::Imm || a.kind == OperandKind::Symbol)
		{
			load_into(select_scratch_, a, kind);
			a = Operand::make_reg(select_scratch_);
		}
		if (b.kind == OperandKind::Mem || b.kind == OperandKind::Symbol)
		{
			// A widened memory operand can become the first operand after the
			// swap above. Preserve its scratch register when loading the other.
			const Reg scratch = a.kind == OperandKind::Reg && a.reg == emit_scratch_ ? select_scratch_ : emit_scratch_;
			load_into(scratch, b, kind);
			b = Operand::make_reg(scratch);
		}

		if (level_ >= 1 && b.kind == OperandKind::Imm && (a.kind == OperandKind::Mem || a.kind == OperandKind::Reg))
		{
			const unsigned original = register_bytes(test_type.kind());
			const uint64_t all = original == 8 ? ~uint64_t(0) : (uint64_t(1) << (8 * original)) - 1;
			const uint64_t mask = static_cast<uint64_t>(b.imm) & all;
			if (mask != 0)
			{
				unsigned offset = a.kind == OperandKind::Mem && folded_memory
					? static_cast<unsigned>(__builtin_ctzll(mask)) / 8
					: 0;
				uint64_t window = mask >> (8 * offset);
				unsigned bytes = window <= 0xff ? 1 : window <= 0xffff ? 2 : window <= 0xffffffff ? 4 : 8;
				// (Two bytes of a wider operand are tested as four: a 16-bit
				// immediate changes the instruction's length under its prefix,
				// which the decoder predicts wrongly.)
				if (bytes == 2 && original >= 4)
				{
					offset = std::min(offset, original - 4);
					window = mask >> (8 * offset);
					bytes = 4;
				}
				if (bytes < original && offset + bytes <= original &&
					(a.kind != OperandKind::Mem || static_cast<int64_t>(a.disp) + offset <= INT32_MAX))
				{
					if (a.kind == OperandKind::Mem)
						a = a.displaced(static_cast<int32_t>(offset));
					b = Operand::make_imm(static_cast<int64_t>(window));
					test_type = Type::scalar(bytes == 1 ? TypeKind::U8 : bytes == 2 ? TypeKind::U16 : TypeKind::U32);
				}
			}
		}
		// (A memory operand tested against an immediate stays in memory: the
		// test and its branch are two operations either way, and the load into
		// a register a third instruction.)
		emit2(Op::Test, test_type.kind(), a, b);
	}
	return cond;
}

void FunctionSelector::emit_compare_jump(const Instruction& compare, uint32_t on_true, uint32_t on_false)
{
	// A compare with zero of a tested `x & y`: the branch takes its test.
	auto emit_test_jump = [&](const Instruction& conj, bool set) {
		const Cond cond = emit_and_test(conj, set);
		Inst& j = emit1(Op::Jcc, TypeKind::Void, Operand::make_label(on_true));
		j.sub = cond;
		emit1(Op::Jmp, TypeKind::Void, Operand::make_label(on_false));
	};
	// An atomic operation's own flags (fuse_atomic) say its result is not
	// zero: a compare-exchange took place, an add's sum is nonzero.
	auto atomic = [](const Instruction& inst) {
		return inst.op == Opcode::AtomicCompareExchange || inst.op == Opcode::AtomicAddFetch;
	};
	auto emit_flag_jump = [&](const Instruction& operation, bool set) {
		const Cond nonzero = operation.op == Opcode::AtomicCompareExchange ? CC_E : CC_NE;
		Inst& j = emit1(Op::Jcc, TypeKind::Void, Operand::make_label(on_true));
		j.sub = set ? nonzero : invert(nonzero);
		emit1(Op::Jmp, TypeKind::Void, Operand::make_label(on_false));
	};
	if (atomic(compare))
	{
		emit_flag_jump(compare, true);
		return;
	}
	// A tested `and` the branch reads directly, or through a compare with zero.
	if (compare.op == Opcode::Binary)
	{
		emit_test_jump(compare, true);
		return;
	}
	const Value tested = compare.op == Opcode::Compare ? resolve(compare.ops[0]) : Value::none();
	if (tested.kind == ValueKind::Temp && (temps_[tested.index].flags & TF_TESTED) &&
		atomic(body_->instructions[body_->temps[tested.index].def]))
	{
		emit_flag_jump(body_->instructions[body_->temps[tested.index].def],
			static_cast<ComparePredicate>(compare.sub) == ComparePredicate::Ne);
		return;
	}
	if (tested.kind == ValueKind::Temp && (temps_[tested.index].flags & TF_TESTED))
	{
		emit_test_jump(body_->instructions[body_->temps[tested.index].def],
			static_cast<ComparePredicate>(compare.sub) == ComparePredicate::Ne);
		return;
	}
	const Type type = compare.type;
	const TypeKind kind = type.is_pointer() ? TypeKind::Ptr : type.kind();
	const Operand t = Operand::make_label(on_true);
	const Operand f = Operand::make_label(on_false);
	if (kind != TypeKind::I128 && !type.is_float())
	{
		const Cond cond = compare_flags(compare);
		Inst& j = emit1(Op::Jcc, TypeKind::Void, t);
		j.sub = cond;
		emit1(Op::Jmp, TypeKind::Void, f);
		return;
	}
	const ComparePredicate pred = static_cast<ComparePredicate>(compare.sub);
	Operand a = rm_operand(compare.ops[0], type, select_scratch_);
	Operand b = rm_operand(compare.ops[1], type, emit_scratch_);
	if (kind == TypeKind::I128)
	{
		Inst& mir = emit3(Op::WideCmpBranch, kind, a, b, t);
		mir.sub = static_cast<uint8_t>(pred);
		mir.aux = on_false;
		return;
	}
	if (type.is_float())
	{
		// ucomis: CF for below or unordered, ZF for equal or unordered,
		// PF for unordered. Ordered predicates use the above forms.
		bool swap = pred == ComparePredicate::Lt || pred == ComparePredicate::Le || pred == ComparePredicate::Ugt ||
			pred == ComparePredicate::Uge;
		if (swap)
			std::swap(a, b);
		emit2(Op::FCmp, kind, a, b);
		auto jcc = [&](Cond cond, const Operand& label) {
			Inst& j = emit1(Op::Jcc, TypeKind::Void, label);
			j.sub = cond;
		};
		// A value against itself (a NaN test) is unordered or equal: PF
		// alone decides.
		if ((pred == ComparePredicate::Eq || pred == ComparePredicate::Ne) &&
			resolve(compare.ops[0]) == resolve(compare.ops[1]))
		{
			jcc(CC_P, pred == ComparePredicate::Ne ? t : f);
			emit1(Op::Jmp, TypeKind::Void, pred == ComparePredicate::Ne ? f : t);
			return;
		}
		switch (pred)
		{
		case ComparePredicate::Eq:
			jcc(CC_P, f);
			jcc(CC_E, t);
			break;
		case ComparePredicate::Ne:
			jcc(CC_P, t);
			jcc(CC_NE, t);
			break;
		case ComparePredicate::Gt:
		case ComparePredicate::Lt:
			jcc(CC_A, t);
			break;
		case ComparePredicate::Ge:
		case ComparePredicate::Le:
			jcc(CC_AE, t);
			break;
		// The unordered-or predicates hold on CF (Ult, Ugt) or CF|ZF (Ule,
		// Uge) of the possibly swapped compare, as their materialized forms.
		case ComparePredicate::Ule:
		case ComparePredicate::Uge:
			jcc(CC_A, f);
			emit1(Op::Jmp, TypeKind::Void, t);
			return;
		default:
			jcc(CC_AE, f);
			emit1(Op::Jmp, TypeKind::Void, t);
			return;
		}
		emit1(Op::Jmp, TypeKind::Void, f);
		return;
	}
}

// The flags of a compare (or logical not: its operand against zero) fused
// into its reader, and the condition that holds when it does. A floating
// compare is not an equality.
Cond FunctionSelector::compare_flags(const Instruction& compare)
{
	const Type type = compare.type;
	const TypeKind kind = type.is_pointer() ? TypeKind::Ptr : type.kind();
	const bool logical_not = compare.op == Opcode::Unary;
	ComparePredicate pred = logical_not ? ComparePredicate::Eq : static_cast<ComparePredicate>(compare.sub);
	Operand a = rm_operand(compare.ops[0], type, select_scratch_);
	if (type.is_float())
	{
		// As float_setcc: the same swaps, and the same conditions.
		Operand right = rm_operand(compare.ops[1], type, emit_scratch_);
		const bool swap = pred == ComparePredicate::Lt || pred == ComparePredicate::Le ||
			pred == ComparePredicate::Ugt || pred == ComparePredicate::Uge;
		if (swap)
			std::swap(a, right);
		emit2(Op::FCmp, kind, a, right);
		switch (pred)
		{
		case ComparePredicate::Gt:
		case ComparePredicate::Lt:
			return CC_A;
		case ComparePredicate::Ge:
		case ComparePredicate::Le:
			return CC_AE;
		case ComparePredicate::Ult:
		case ComparePredicate::Ugt:
			return CC_B;
		default:
			return CC_BE;
		}
	}
	Operand b = logical_not ? Operand::make_imm(0) : rm_operand(compare.ops[1], type, emit_scratch_);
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
		load_into(select_scratch_, a, kind);
		a = Operand::make_reg(select_scratch_);
	}
	const TypeKind width = logical_not ? kind : compare_width(compare, a);
	// Prefer the register/memory compare form; reverse its predicate too.
	if (a.kind == OperandKind::Mem && b.kind == OperandKind::Reg)
	{
		std::swap(a, b);
		pred = swapped(pred);
	}
	emit2(Op::Cmp, width, a, b);
	return int_cond(pred);
}

void FunctionSelector::emit_switch(const Instruction& inst)
{
	const lowir::FunctionBody& body = *body_;
	// Cases compare at the selector's own type, which an extension folded
	// into a narrower source keeps (its register holds the extended value).
	const Value sel = resolve(inst.ops[0]);
	const bool typed = inst.ops[0].kind == ValueKind::Temp;
	const Type type = typed ? type_of(inst.ops[0]) : Type::scalar(TypeKind::I64);
	if (sel.kind == ValueKind::Float || type.is_float())
		throw BackendError("switch requires an integer selector");
	const TypeKind kind = type.is_pointer() ? TypeKind::Ptr : type.kind();
	const uint32_t fallback = edge_target(inst.ops[1].index);
	if (kind == TypeKind::I128)
	{
		// An i128 selector (in memory) compared with each case's value: the
		// equality in the emitter scratch, then a branch on it.
		const Operand wide = rm_operand(sel, type, select_scratch_);
		for (uint32_t k = 0; k + 1 < inst.extra_count; k += 2)
		{
			const Value value = resolve(body.operands[inst.extra_first + k]);
			const uint32_t target = edge_target(body.operands[inst.extra_first + k + 1].index);
			Inst& equal = emit3(Op::WideSetcc, TypeKind::I128, Operand::make_reg(emit_scratch_), wide,
				rm_operand(value, type, emit_scratch_));
			equal.sub = static_cast<uint8_t>(ComparePredicate::Eq);
			emit2(Op::Cmp, TypeKind::I64, Operand::make_reg(emit_scratch_), Operand::make_imm(0));
			Inst& j = emit1(Op::Jcc, TypeKind::Void, Operand::make_label(target));
			j.sub = CC_NE;
		}
		emit1(Op::Jmp, TypeKind::Void, Operand::make_label(fallback));
		return;
	}
	Operand s = rm_operand(sel, type, select_scratch_);
	if (emit_clustered_switch(inst, s, kind, fallback))
		return;
	if (s.kind != OperandKind::Reg)
	{
		load_into(select_scratch_, s, kind == TypeKind::Ptr ? TypeKind::Ptr : kind);
		s = Operand::make_reg(select_scratch_);
	}
	else if (eh_model_ == EhModel::Host && sel.kind == ValueKind::Temp && sel.index < body.parameter_count &&
		sel.index < narrow_observed_.size() && !narrow_observed_[sel.index] &&
		narrow_integer(body.temps[sel.index].type.kind()) && body.temps[sel.index].type.kind() != TypeKind::I1)
	{
		// A narrow parameter (or an extension aliased to it) the entry left
		// as the caller passed it (narrow_params_observed): extended here,
		// for the compares and the 64-bit index arithmetic below.
		const TypeKind from = body.temps[sel.index].type.kind();
		emit2(signed_integer(from) ? Op::Sext : Op::Zext, from, Operand::make_reg(select_scratch_), s);
		s = Operand::make_reg(select_scratch_);
	}
	for (uint32_t k = 0; k + 1 < inst.extra_count; k += 2)
	{
		const Value value = resolve(body.operands[inst.extra_first + k]);
		const uint32_t target = edge_target(body.operands[inst.extra_first + k + 1].index);
		Operand c = rm_operand(value, Type::scalar(kind), emit_scratch_);
		if (c.kind == OperandKind::Symbol)
		{
			load_into(emit_scratch_, c, TypeKind::Ptr);
			c = Operand::make_reg(emit_scratch_);
		}
		emit2(Op::Cmp, kind, s, c);
		Inst& j = emit1(Op::Jcc, TypeKind::Void, Operand::make_label(target));
		j.sub = CC_E;
	}
	emit1(Op::Jmp, TypeKind::Void, Operand::make_label(fallback));
}

namespace {

// A bit-test window: cases within 64 values for at most five targets,
// worth it from three clusters. A switch of more targets may take a jump
// table, whose indirect jump mispredicts more than a few predictable
// compares for few targets (as GCC's lowering avoids).
const uint32_t kBitTestTargets = machine::kNativeSwitchTargets;
const uint32_t kBitTestMinClusters = 3;
// A run of consecutive case values with one target.
using machine::CaseCluster;

bool fits_i32(int64_t v)
{
	return v >= INT32_MIN && v <= INT32_MAX;
}

// The values a register of an integer type holds (canonical form).
void type_bounds(TypeKind kind, int64_t& lo, int64_t& hi)
{
	switch (kind)
	{
	case TypeKind::I8:
		lo = INT8_MIN;
		hi = INT8_MAX;
		return;
	case TypeKind::U8:
		lo = 0;
		hi = UINT8_MAX;
		return;
	case TypeKind::I16:
		lo = INT16_MIN;
		hi = INT16_MAX;
		return;
	case TypeKind::U16:
		lo = 0;
		hi = UINT16_MAX;
		return;
	case TypeKind::I32:
		lo = INT32_MIN;
		hi = INT32_MAX;
		return;
	case TypeKind::U32:
		lo = 0;
		hi = UINT32_MAX;
		return;
	default:
		lo = INT64_MIN;
		hi = INT64_MAX;
		return;
	}
}

bool signed_kind(TypeKind kind)
{
	return kind == TypeKind::I8 || kind == TypeKind::I16 || kind == TypeKind::I32 || kind == TypeKind::I64;
}

} // namespace

// Dense switches use bounded jump tables at every level. O1+ also tests
// runs of consecutive values per target
// (one compare for a single value or a run reaching the type's bound, a
// subtract and an unsigned compare otherwise), the densest window of at
// least three runs within 64 values for at most five targets last as a
// bounds check and a bit test per target; a dense switch of more targets
// stays a jump table. False (linear compares) when a bound needs more
// than an imm32.
bool FunctionSelector::emit_clustered_switch(
	const Instruction& inst, const Operand& input, TypeKind kind, uint32_t fallback)
{
	// Small baseline switches need no case collection or sorting.
	if (level_ < 1 && inst.extra_count < 2 * (kBitTestTargets + 1))
		return false;
	const lowir::FunctionBody& body = *body_;
	Operand selector = input;
	// A narrow parameter the entry left as the caller passed it.
	auto unextended = [&]() {
		const Value source = resolve(inst.ops[0]);
		return eh_model_ == EhModel::Host && source.kind == ValueKind::Temp && source.index < body.parameter_count &&
			source.index < narrow_observed_.size() && !narrow_observed_[source.index] &&
			narrow_integer(body.temps[source.index].type.kind()) &&
			body.temps[source.index].type.kind() != TypeKind::I1;
	};
	auto canonicalize = [&](bool word) {
		if (selector.kind != OperandKind::Reg)
		{
			load_into(select_scratch_, selector, word ? TypeKind::U32 : kind);
			selector = Operand::make_reg(select_scratch_);
			return;
		}
		if (!word && unextended())
		{
			const TypeKind from = body.temps[resolve(inst.ops[0]).index].type.kind();
			emit2(signed_integer(from) ? Op::Sext : Op::Zext, from, Operand::make_reg(select_scratch_), selector);
			selector = Operand::make_reg(select_scratch_);
		}
	};
	// Only the impossible continuation itself is dispensable. A call
	// before it can still perform a reachable action or leave by unwinding.
	auto undefined_target = [&](uint32_t id) {
		const lowir::Block& block = body.blocks[id];
		return block.first != lowir::kNoId && block.first == block.last &&
			body.instructions[block.first].op == Opcode::Unreachable;
	};
	const bool undefined_default = undefined_target(inst.ops[1].index);
	std::vector<std::pair<int64_t, uint32_t>> cases;
	for (uint32_t k = 0; k + 1 < inst.extra_count; k += 2)
	{
		if (undefined_target(body.operands[inst.extra_first + k + 1].index))
			continue;
		const Value value = resolve(body.operands[inst.extra_first + k]);
		if (value.kind != ValueKind::Integer)
			return false;
		cases.push_back(std::make_pair(
			imm_for(value, Type::scalar(kind)).imm, edge_target(body.operands[inst.extra_first + k + 1].index)));
	}
	if (cases.empty())
	{
		emit1(Op::Jmp, TypeKind::Void, Operand::make_label(fallback));
		return true;
	}
	std::vector<CaseCluster> clusters;
	std::vector<uint32_t> targets;
	machine::cluster_switch_cases(cases, clusters, targets, kBitTestTargets);
	// A dense switch of more targets: a bounds check and a jump through a
	// table of its targets (holes take the default). The index is the
	// selector minus the lowest case, compared unsigned against the
	// entry count. Registers hold an integer's canonical 64-bit form
	// (sign- or zero-extended by its type), and so do the cases (imm_for),
	// so the 64-bit difference is the entry for every integer type.
	const int64_t low = cases.front().first, high = cases.back().first;
	const uint64_t span = static_cast<uint64_t>(high) - static_cast<uint64_t>(low);
	if (jump_tables_ && machine::native_table(cases, clusters.size(), targets.size()) && fits_i32(low))
	{
		canonicalize(false);
		const uint32_t entries = static_cast<uint32_t>(span + 1);
		const uint32_t first = static_cast<uint32_t>(out_->jump_targets.size());
		out_->jump_targets.resize(first + entries, fallback);
		for (size_t k = cases.size(); k-- > 0;) // the first case of a repeated value wins
			out_->jump_targets[first +
				static_cast<uint32_t>(static_cast<uint64_t>(cases[k].first) - static_cast<uint64_t>(low))] =
				cases[k].second;
		// The table reads its index where the selector is (the emitter forms
		// the target in a scratch register); a lowest case other than zero
		// takes the difference into r10.
		Operand table_index = selector;
		if (low != 0)
		{
			table_index = Operand::make_reg(select_scratch_);
			if (selector.reg == select_scratch_)
				emit2(Op::Sub, TypeKind::I64, table_index, Operand::make_imm(low, low < 0 ? -1 : 0));
			else if (low != INT32_MIN)
				emit2(Op::Lea, TypeKind::I64, table_index, Operand::make_mem(selector.reg, static_cast<int32_t>(-low)));
			else
			{
				emit2(Op::Mov, TypeKind::I64, table_index, selector);
				emit2(Op::Sub, TypeKind::I64, table_index, Operand::make_imm(low, -1));
			}
		}
		// With an impossible default, every defined selector indexes the
		// table; holes and values outside its range need no chosen behavior.
		if (!undefined_default)
		{
			emit2(Op::Cmp, TypeKind::I64, table_index, Operand::make_imm(entries - 1));
			Inst& bound = emit1(Op::Jcc, TypeKind::Void, Operand::make_label(fallback));
			bound.sub = CC_A;
		}
		Inst& table = emit1(Op::JumpTable, TypeKind::Void, table_index);
		table.aux = first;
		table.aux2 = entries;
		++stats_.jump_tables;
		return true;
	}
	if (level_ < 1)
		return false;
	// Validate before pricing windows; unsupported constants use the
	// caller's general comparisons without any speculative emission.
	bool prefix = clusters.front().lo == 0;
	for (size_t k = 0; k < clusters.size(); ++k)
	{
		const CaseCluster& c = clusters[k];
		if (!fits_i32(c.lo) || !fits_i32(c.hi) || !fits_i32(c.hi - c.lo))
			return false;
		prefix = prefix && (k == 0 || clusters[k - 1].hi + 1 == c.lo);
	}
	// A contiguous nonnegative prefix needs comparisons only. Its narrow
	// selector can stay in the caller's register, with no 64-bit index.
	const bool word = prefix && (kind == TypeKind::I32 || kind == TypeKind::U32);
	// An unextended 32-bit parameter compares at its own width, and an offset
	// from it forms at that width (clearing the index's upper half). It stays
	// in its register, where a search tree's deferred blocks still read it.
	const bool narrow = !word && selector.kind == OperandKind::Reg &&
		(kind == TypeKind::I32 || kind == TypeKind::U32) && unextended() &&
		body.temps[resolve(inst.ops[0]).index].type.kind() == kind;
	if (!narrow)
		canonicalize(word);
	const TypeKind test_kind = word ? TypeKind::U32 : kind;
	int64_t tmin = 0, tmax = 0;
	type_bounds(test_kind, tmin, tmax);
	// Instructions to test one cluster on its own.
	auto test_cost = [&](const CaseCluster& c) {
		return prefix || c.lo == c.hi || c.lo == tmin || c.hi == tmax ? 2 : 4;
	};
	// The window: the clusters within 64 values for few targets whose own
	// tests cost the most more than the window's (an index, a bounds check,
	// a mask and a bit test per target).
	// (Of windows saving as much, the one covering the most values: the
	// runs left outside it, tested one by one first, are then the fewest
	// values, and their branches mostly fall through.)
	size_t wfirst = clusters.size(), wpast = clusters.size();
	int best = 0;
	int64_t best_cover = 0;
	for (size_t i = 0; i < clusters.size(); ++i)
	{
		std::vector<uint32_t> seen;
		int own = 0;
		int64_t cover = 0;
		for (size_t k = i; k < clusters.size() && clusters[k].hi - clusters[i].lo < 64; ++k)
		{
			if (std::find(seen.begin(), seen.end(), clusters[k].target) == seen.end())
			{
				if (seen.size() == kBitTestTargets)
					break;
				seen.push_back(clusters[k].target);
			}
			own += test_cost(clusters[k]);
			cover += clusters[k].hi - clusters[k].lo + 1;
			const int saved = own - (4 + 3 * static_cast<int>(seen.size()));
			if (k + 1 - i >= kBitTestMinClusters &&
				(saved > best || (saved == best && saved > 0 && cover > best_cover)))
			{
				best = saved;
				best_cover = cover;
				wfirst = i;
				wpast = k + 1;
			}
		}
	}
	SwitchTree tree;
	tree.selector = selector.reg;
	tree.kind = test_kind;
	tree.sign = signed_kind(test_kind);
	tree.narrow = narrow;
	tree.fallback = fallback;
	tree.location = location_;
	for (size_t i = 0; i < clusters.size(); ++i)
	{
		if (i >= wfirst && i < wpast)
		{
			if (i == wfirst)
				tree.tests.push_back(SwitchTest{ clusters[wfirst].lo, clusters[wpast - 1].hi, fallback, true });
			const CaseCluster& c = clusters[i];
			const int64_t lo = clusters[wfirst].lo;
			const uint64_t bits = (c.hi - c.lo == 63 ? ~0ull : ((1ull << (c.hi - c.lo + 1)) - 1)) << (c.lo - lo);
			size_t m = 0;
			while (m < tree.masks.size() && tree.masks[m].second != c.target)
				++m;
			if (m == tree.masks.size())
				tree.masks.push_back(std::make_pair(0ull, c.target));
			tree.masks[m].first |= bits;
			continue;
		}
		tree.tests.push_back(SwitchTest{ clusters[i].lo, clusters[i].hi, clusters[i].target, false });
	}
	// O2+: machine::kNativeSearchRuns tests or more with gaps between them
	// (values the fallback takes; a run of consecutive cases, an
	// enumeration's, keeps its order) search by halves. Not a selector in a
	// scratch register, which would not survive into the subtrees' blocks.
	uint32_t gaps = 0;
	for (size_t i = 1; i < tree.tests.size(); ++i)
		gaps += tree.tests[i].lo > tree.tests[i - 1].hi + 1 ? 1 : 0;
	tree.tree = level_ >= 1 && tree.tests.size() >= machine::kNativeSearchRuns && gaps >= machine::kNativeSearchGaps &&
		selector.kind == OperandKind::Reg && selector.reg < 16 && selector.reg != select_scratch_ &&
		selector.reg != emit_scratch_;
	// A window covering more values than the runs outside it goes first
	// (taken as the likelier, with no profile), the runs in a deferred
	// block its bounds check jumps to: a selector the window takes skips
	// their tests. (The selector must survive into that block.)
	int64_t outside = 0;
	for (const SwitchTest& c : tree.tests)
		outside += c.window ? 0 : c.hi - c.lo + 1;
	tree.window_first = !tree.tree && wfirst < wpast && outside != 0 && best_cover > outside &&
		selector.kind == OperandKind::Reg && selector.reg < 16 && selector.reg != select_scratch_ &&
		selector.reg != emit_scratch_;
	switches_.trees.push_back(tree);
	emit_switch_tests(
		static_cast<uint32_t>(switches_.trees.size() - 1), 0, static_cast<uint32_t>(tree.tests.size()), tmin, tmax);
	return true;
}

// Switch tree `index`'s tests [first, past), the selector known within
// [lo, hi]: four or more test whether it is below the middle test's lowest
// value (the lower half in a deferred block) and go on with the upper
// half; fewer test each run (one compare when a known bound meets it, a
// subtract and an unsigned compare otherwise), the window last (a bounds
// check unless known, then a bit test per target), then the fallback.
void FunctionSelector::emit_switch_tests(
	uint32_t index, uint32_t first, uint32_t past, int64_t lo, int64_t hi, bool outside_window, bool compared)
{
	const SwitchTree& t = switches_.trees[index];
	const Operand selector = Operand::make_reg(t.selector);
	auto imm = [](int64_t v) { return Operand::make_imm(v, v < 0 ? -1 : 0); };
	auto jump = [&](Cond cond, uint32_t target) {
		Inst& j = emit1(Op::Jcc, TypeKind::Void, Operand::make_label(target));
		j.sub = cond;
	};
	// selector - v in a scratch register the selector is not in (or in
	// place: a linear switch's selector in the scratch, for its last use).
	const TypeKind index_kind = t.narrow ? TypeKind::U32 : TypeKind::I64;
	auto offset = [&](int64_t v, bool last) {
		if (v == 0)
			return t.selector;
		const Reg r = t.selector != select_scratch_ || last ? select_scratch_ : emit_scratch_;
		if (t.selector != r)
			emit2(Op::Mov, index_kind, Operand::make_reg(r), selector);
		emit2(Op::Sub, index_kind, Operand::make_reg(r), imm(v));
		return r;
	};
	if (t.tree && past - first >= 4)
	{
		const uint32_t middle = (first + past) / 2;
		const int64_t pivot = t.tests[middle].lo;
		const SwitchNode node = { index, first, middle, lo, pivot - 1, switches_.extra_mir++, outside_window };
		switches_.nodes.push_back(node);
		emit2(Op::Cmp, t.kind, selector, imm(pivot));
		jump(t.sign ? CC_L : CC_B, node.mir);
		emit_switch_tests(index, middle, past, pivot, hi, false, true);
		return;
	}
	// (The upper half's first test of a value the middle compare just
	// compared reads its flags.)
	bool flags = compared && lo == t.tests[first].lo;
	const SwitchTest* window = nullptr;
	if (t.window_first && !outside_window)
	{
		// The window first; a selector outside it tests the runs in a
		// deferred block.
		const SwitchTest* w = nullptr;
		for (uint32_t i = first; i < past && w == nullptr; ++i)
			w = t.tests[i].window ? &t.tests[i] : nullptr;
		const Reg r = offset(w->lo, false);
		const SwitchNode node = { index, first, past, lo, hi, switches_.extra_mir++, true };
		switches_.nodes.push_back(node);
		emit2(Op::Cmp, index_kind, Operand::make_reg(r), imm(w->hi - w->lo));
		jump(CC_A, node.mir);
		for (const std::pair<uint64_t, uint32_t>& m : t.masks)
		{
			emit2(Op::Mov, TypeKind::I64, Operand::make_reg(emit_scratch_),
				Operand::make_imm(static_cast<int64_t>(m.first), static_cast<int64_t>(m.first) < 0 ? -1 : 0));
			emit2(Op::Bt, TypeKind::I64, Operand::make_reg(emit_scratch_), Operand::make_reg(r));
			jump(CC_B, m.second);
		}
		emit1(Op::Jmp, TypeKind::Void, Operand::make_label(t.fallback));
		return;
	}
	// Earlier failed tests can exclude a contiguous unsigned prefix.
	// A following run then needs only its upper bound, not a new offset.
	uint64_t excluded_prefix = 0;
	for (uint32_t i = first; i < past; ++i)
	{
		const SwitchTest& c = t.tests[i];
		if (c.window)
		{
			if (!outside_window)
				window = &c;
			continue;
		}
		if (c.lo <= lo && c.hi >= hi)
		{
			emit1(Op::Jmp, TypeKind::Void, Operand::make_label(c.target));
			return;
		}
		if (c.lo == c.hi)
		{
			if (!(flags && i == first))
				emit2(Op::Cmp, t.kind, selector, imm(c.lo));
			jump(CC_E, c.target);
		}
		else if (c.lo >= 0 && static_cast<uint64_t>(c.lo) == excluded_prefix && excluded_prefix != 0)
		{
			emit2(Op::Cmp, t.kind, selector, imm(c.hi));
			jump(CC_BE, c.target);
		}
		else if (c.lo <= lo)
		{
			emit2(Op::Cmp, t.kind, selector, imm(c.hi));
			jump(t.sign ? CC_LE : CC_BE, c.target);
		}
		else if (c.hi >= hi)
		{
			emit2(Op::Cmp, t.kind, selector, imm(c.lo));
			jump(t.sign ? CC_GE : CC_AE, c.target);
		}
		else
		{
			const Reg r = offset(c.lo, false);
			emit2(Op::Cmp, index_kind, Operand::make_reg(r), imm(c.hi - c.lo));
			jump(CC_BE, c.target);
		}
		if (c.lo >= 0 && static_cast<uint64_t>(c.lo) == excluded_prefix)
			excluded_prefix = static_cast<uint64_t>(c.hi) + 1;
	}
	if (window != nullptr)
	{
		const Reg r = offset(window->lo, true);
		if (!(window->lo <= lo && window->hi >= hi))
		{
			emit2(Op::Cmp, index_kind, Operand::make_reg(r), imm(window->hi - window->lo));
			jump(CC_A, t.fallback);
		}
		for (const std::pair<uint64_t, uint32_t>& m : t.masks)
		{
			emit2(Op::Mov, TypeKind::I64, Operand::make_reg(emit_scratch_),
				Operand::make_imm(static_cast<int64_t>(m.first), static_cast<int64_t>(m.first) < 0 ? -1 : 0));
			emit2(Op::Bt, TypeKind::I64, Operand::make_reg(emit_scratch_), Operand::make_reg(r));
			jump(CC_B, m.second);
		}
	}
	emit1(Op::Jmp, TypeKind::Void, Operand::make_label(t.fallback));
}

// ---------------------------------------------------------------------------
// Exception handling (the course's handler-stack runtime ABI; the host
// model's regions are host_eh.cpp's static facts)

void FunctionSelector::emit_eh(uint32_t id)
{
	const Instruction& inst = body_->instructions[id];
	// Host EH regions and leading clauses are static facts (host_eh.cpp);
	// a catch-all after a landing's leading clauses sets the selector no
	// clause set.
	if (eh_model_ == EhModel::Host)
	{
		if (inst.op == Opcode::EhCatchAll && eh_.eh_sites_[id] != 0)
		{
			Inst& clause = emit1(Op::CatchAll, TypeKind::Void, Operand::make_frame(out_->eh.slot + 8));
			clause.aux = static_cast<uint32_t>(inst.immediate);
		}
		return;
	}
	switch (inst.op)
	{
	case Opcode::EhTry:
	case Opcode::EhCleanup:
	{
		// A bare `eh_cleanup` is a landing's cleanup clause: it installs no
		// handler, and the landing's own try record becomes a cleanup record
		// its `eh_end` pops (the `exception` read leaves it).
		if (inst.ops[0].kind != ValueKind::Block)
		{
			emit(Op::EhMark);
			return;
		}
		Inst& push = emit(Op::EhPush);
		push.ops[0] = Operand::make_label(blocks_[layout_of_[inst.ops[0].index]].mir);
		push.nops = 1;
		push.aux = inst.op == Opcode::EhTry ? kEhTry : kEhCleanup;
		if (!out_->eh_records_pushed)
			push.aux2 = static_cast<uint32_t>(frame_alloc(kEhRecordBytes, 8));
		return;
	}
	case Opcode::EhEnd:
		emit(Op::EhPop);
		return;
	// A clause of the landing being entered: the runtime matches the
	// exception against the clause's type (none for `...`) and, if no
	// earlier clause of the landing matched, sets the selector.
	case Opcode::EhCatch:
	case Opcode::EhCatchAll:
	{
		Inst& clause = emit(Op::EhCatch);
		clause.aux = static_cast<uint32_t>(inst.immediate);
		if (inst.op == Opcode::EhCatch)
		{
			clause.ops[0] = Operand::make_symbol(inst.ops[0].index);
			clause.nops = 1;
		}
		return;
	}
	default:
		throw BackendError("exception filters are not supported by the native runtime");
	}
}

} // namespace native
