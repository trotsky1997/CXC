#include <cstring>

#include "opt/function_ir.h"

#include <algorithm>
#include <string>

#include "lowir/assembly.h"
#include "lowir/builder.h"
#include "lowir/literals.h"
#include "support/flat_map.h"

namespace opt {

using namespace lowir;

bool call_may_write_memory(const Program& program, const Instruction& call)
{
	if (call.ops[0].is(ValueKind::Symbol) && call.ops[0].index < program.read_only_functions.size() &&
		program.read_only_functions[call.ops[0].index] != 0)
		return false;
	const Signature* boundary = program.call_boundary(call);
	return boundary == nullptr ||
		(boundary->boundary.effects != ir_model::CFXM_READNONE &&
			boundary->boundary.effects != ir_model::CFXM_READONLY);
}

bool may_unwind(const Program& program, const Instruction& inst)
{
	if (inst.op == Opcode::Throw || inst.op == Opcode::Resume)
		return true;
	if (inst.op != Opcode::Call)
		return assembly_may_unwind(program, inst);
	const Signature* boundary = program.call_boundary(inst);
	return boundary == nullptr || boundary->boundary.unwind != ir_model::CUM_NO;
}

std::vector<uint8_t> escaped_slots(const FunctionBody& body, bool any_index)
{
	std::vector<uint8_t> escaped(body.slots.size(), 0);
	std::vector<uint32_t> slot_of(body.temps.size(), kNoId); // the slot a temp's address is in
	auto slot_in = [&](const Value& v) {
		if (v.is(ValueKind::Slot))
			return v.index;
		return v.is(ValueKind::Temp) && v.index < slot_of.size() ? slot_of[v.index] : kNoId;
	};
	auto leaves = [&](const Value& v) {
		const uint32_t slot = slot_in(v);
		if (slot != kNoId)
			escaped[slot] = 1;
	};
	for (BlockId b : body.layout)
		for (InstId i = body.blocks[b].first; i != kNoId; i = body.instructions[i].next)
		{
			const Instruction& inst = body.instructions[i];
			// Frame-address observations can reach storage without naming a
			// slot. Keep every slot conservatively exposed in that case.
			if (inst.op == Opcode::FrameAddress)
			{
				std::fill(escaped.begin(), escaped.end(), 1);
				return escaped;
			}
			if (inst.op == Opcode::Addr || (inst.op == Opcode::Copy && inst.type.is_pointer()) ||
				(inst.op == Opcode::Index && (any_index || inst.ops[1].is(ValueKind::Integer))))
			{
				if (inst.result != kNoId)
					slot_of[inst.result] = slot_in(inst.ops[0]);
				continue;
			}
			if (inst.op == Opcode::Phi) // (its inputs may be defined later in layout)
				continue;
			uint32_t position = 0;
			for_each_operand(body, inst, [&](const Value& v) {
				const uint32_t at = position++;
				// An object return reads the storage's value, as an object load
				// does; returning a pointer still exposes its address.
				if (!((inst.op == Opcode::Load && at == 0) ||
						(inst.op == Opcode::Return && inst.type.is_object() && at == 0) ||
						(inst.op == Opcode::Store && at == 1) || inst.op == Opcode::CopyObject ||
						inst.op == Opcode::ZeroInit))
					leaves(v);
			});
		}
	for (BlockId b : body.layout)
		for (InstId i = body.blocks[b].first; i != kNoId && body.instructions[i].op == Opcode::Phi;
			i = body.instructions[i].next)
			for_each_operand(body, body.instructions[i], leaves);
	return escaped;
}

bool exclusive_result_escapes(const Program& program, const FunctionBody& body)
{
	if (body.parameter_count == 0)
		return true;
	// Derivation edges, independent of block layout. Each pointer step has
	// one parent; phi/select uses conservatively prevent the proof below.
	std::vector<TempId> first(body.temps.size(), kNoId), next(body.temps.size(), kNoId), work;
	const auto step = [](const Instruction& inst) {
		return inst.result != kNoId &&
			(inst.op == Opcode::Addr || inst.op == Opcode::Index ||
				(inst.op == Opcode::Copy && inst.type.is_pointer()));
	};
	for (BlockId b : body.layout)
		for (InstId i = body.blocks[b].first; i != kNoId; i = body.instructions[i].next)
		{
			const Instruction& inst = body.instructions[i];
			if (inst.op == Opcode::FrameAddress)
				return true;
			if (inst.op == Opcode::Call)
			{
				const Signature* boundary = program.call_boundary(inst);
				if (boundary == nullptr || !boundary->boundary.repeatable)
					return true;
			}
			else if (!is_pure(inst) && inst.op != Opcode::Load && inst.op != Opcode::Store &&
				inst.op != Opcode::CopyObject && inst.op != Opcode::ZeroInit && inst.op != Opcode::Jump &&
				inst.op != Opcode::Branch && inst.op != Opcode::Switch && inst.op != Opcode::Return)
				return true;
			if (step(inst) && inst.ops[0].is(ValueKind::Temp))
			{
				next[inst.result] = first[inst.ops[0].index];
				first[inst.ops[0].index] = inst.result;
			}
		}
	std::vector<uint8_t> derived(body.temps.size(), 0);
	derived[0] = 1;
	work.push_back(0);
	while (!work.empty())
	{
		const TempId parent = work.back();
		work.pop_back();
		for (TempId t = first[parent]; t != kNoId; t = next[t])
			if (!derived[t])
			{
				derived[t] = 1;
				work.push_back(t);
			}
	}
	for (BlockId b : body.layout)
		for (InstId i = body.blocks[b].first; i != kNoId; i = body.instructions[i].next)
		{
			const Instruction& inst = body.instructions[i];
			uint32_t position = 0;
			bool escapes = false;
			for_each_operand(body, inst, [&](Value value) {
				const uint32_t at = position++;
				if (!value.is(ValueKind::Temp) || !derived[value.index])
					return;
				const bool destination = ((inst.op == Opcode::Store || inst.op == Opcode::CopyObject) && at == 1) ||
					(inst.op == Opcode::ZeroInit && at == 0);
				if (!destination && !(step(inst) && at == 0) && inst.op != Opcode::Compare && inst.op != Opcode::Branch)
					escapes = true;
			});
			if (escapes)
				return true;
		}
	return false;
}

void find_allocation_functions(Program& program)
{
	program.allocation_functions.assign(program.symbols.size(), 0);
	for (SymbolId s = 0; s < program.symbols.size(); ++s)
	{
		const Symbol& symbol = program.symbols[s];
		if (symbol.kind != SymbolKind::FunctionDeclaration || symbol.metadata.no_builtin)
			continue;
		const char* spelling = program.spelling(symbol.metadata.object != 0 ? symbol.metadata.object : symbol.name);
		program.allocation_functions[s] = std::strcmp(spelling, "malloc") == 0 ||
			std::strcmp(spelling, "calloc") == 0 || std::strcmp(spelling, "cppgm_builtin_operator_new") == 0 ||
			std::strcmp(spelling, "cppgm_builtin_operator_new_array") == 0;
	}
}

bool allocation_call(const Program& program, const Instruction& inst)
{
	return inst.op == Opcode::Call && inst.ops[0].is(ValueKind::Symbol) && inst.result != kNoId &&
		inst.ops[0].index < program.allocation_functions.size() && program.allocation_functions[inst.ops[0].index] != 0;
}

bool allocated(const Program& program, const FunctionBody& body, Value v)
{
	if (!v.is(ValueKind::Temp) || v.index < body.parameter_count)
		return false;
	const InstId def = body.temps[v.index].def;
	return def != kNoId && fresh_result_call(program, body.instructions[def]);
}

bool releasing_call(const Program& program, const Instruction& inst)
{
	if (inst.op != Opcode::Call || !inst.type.is_void() || !inst.ops[0].is(ValueKind::Symbol) ||
		inst.extra_count != 1 || (inst.flags & IF_SIGNATURE) != 0)
		return false;
	const Symbol& symbol = program.symbols[inst.ops[0].index];
	const Signature* signature = program.call_boundary(inst);
	return symbol.kind == SymbolKind::FunctionDeclaration && !symbol.metadata.no_builtin && signature != nullptr &&
		signature->boundary.arity == ir_model::CAM_FIXED && signature->parameter_count == 1 &&
		program.parameters_of(*signature)[0].type.is_pointer() &&
		std::strcmp(program.spelling(symbol.metadata.object != 0 ? symbol.metadata.object : symbol.name), "free") == 0;
}

bool fresh_result_call(const Program& program, const Instruction& inst)
{
	if (inst.op != Opcode::Call || inst.result == kNoId || !inst.type.is_pointer())
		return false;
	if (allocation_call(program, inst))
		return true;
	const Signature* signature = program.call_boundary(inst);
	return signature != nullptr && signature->boundary.noalias_result;
}

// The most values comes_before follows back from one pointer.
const size_t kOriginWalk = 16;

bool comes_before(const Program& program, const FunctionBody& body, Value v, Value fresh)
{
	Value walk[kOriginWalk];
	size_t count = 0;
	walk[count++] = v;
	for (size_t n = 0; n < count; ++n)
	{
		const Value x = walk[n];
		if (x == fresh)
			return false;
		if (x.is(ValueKind::Slot) || x.is(ValueKind::Symbol) ||
			(x.is(ValueKind::Temp) && x.index < body.parameter_count))
			continue;
		if (!x.is(ValueKind::Temp) || body.temps[x.index].def == kNoId)
			return false;
		const Instruction& d = body.instructions[body.temps[x.index].def];
		bool full = false;
		auto visit = [&](Value y) {
			if (std::find(walk, walk + count, y) != walk + count)
				return;
			if (count == kOriginWalk)
				full = true;
			else
				walk[count++] = y;
		};
		if (fresh_result_call(program, d))
			continue;
		if (d.op == Opcode::Index || d.op == Opcode::Addr || (d.op == Opcode::Copy && d.type.is_pointer()))
			visit(d.ops[0]);
		else if (d.op == Opcode::Phi)
			for (uint32_t k = 1; k < d.extra_count; k += 2)
				visit(body.operands[d.extra_first + k]);
		else
			return false;
		if (full)
			return false;
	}
	return true;
}

namespace {

void build_edges(const Program& program, const FunctionBody& body, Cfg& cfg, bool no_eh)
{
	const uint32_t n = cfg.block_count;
	std::vector<uint32_t>& mark = cfg.scratch;
	mark.assign(n, kNoId);
	for (BlockId b : body.layout)
		cfg.flags[b] |= BF_PLACED;
	for (BlockId b = 0; b < n; ++b)
	{
		cfg.succ_first[b] = static_cast<uint32_t>(cfg.succs.size());
		cfg.handler_first[b] = static_cast<uint32_t>(cfg.handlers.size());
		if ((cfg.flags[b] & BF_PLACED) == 0 || body.blocks[b].last == kNoId)
			continue;
		for (InstId i = no_eh ? kNoId : body.blocks[b].first; i != kNoId; i = body.instructions[i].next)
		{
			const Instruction& inst = body.instructions[i];
			if (is_eh_instruction(inst.op))
				cfg.flags[b] |= BF_EH;
			if ((inst.op == Opcode::EhTry || inst.op == Opcode::EhCleanup) && inst.ops[0].is(ValueKind::Block))
				cfg.handlers.push_back(inst.ops[0].index);
		}
		const Instruction& term = body.instructions[body.blocks[b].last];
		auto add = [&](BlockId s) {
			if (mark[s] != b)
			{
				mark[s] = b;
				cfg.succs.push_back(s);
			}
		};
		for_each_successor(const_cast<FunctionBody&>(body), const_cast<Instruction&>(term), add);
	}
	cfg.succ_first[n] = static_cast<uint32_t>(cfg.succs.size());
	cfg.handler_first[n] = static_cast<uint32_t>(cfg.handlers.size());
	for (uint32_t k = 0; k < cfg.handlers.size(); ++k)
		cfg.flags[cfg.handlers[k]] |= BF_HANDLER;
	cfg.pred_first.assign(n + 1, 0);
	for (uint32_t k = 0; k < cfg.succs.size(); ++k)
		++cfg.pred_first[cfg.succs[k] + 1];
	for (uint32_t b = 0; b < n; ++b)
		cfg.pred_first[b + 1] += cfg.pred_first[b];
	std::vector<uint32_t>& fill = cfg.scratch;
	fill.assign(cfg.pred_first.begin(), cfg.pred_first.end() - 1);
	cfg.preds.assign(cfg.succs.size(), 0);
	for (BlockId b = 0; b < n; ++b)
		for (uint32_t k = cfg.succ_first[b]; k < cfg.succ_first[b + 1]; ++k)
			cfg.preds[fill[cfg.succs[k]]++] = b;
	(void)program;
}

void build_order(const FunctionBody& body, Cfg& cfg)
{
	const uint32_t n = cfg.block_count;
	cfg.dfs_index.assign(n, kNoId);
	cfg.dfs_vertex.clear();
	cfg.dfs_parent.clear();
	if (body.layout.empty())
		return;
	// Iterative DFS: ordinary successors, then handler targets (the
	// postorder collects in rpo, reversed at the end).
	std::vector<std::pair<BlockId, uint32_t>>& stack = cfg.scratch_stack;
	stack.clear();
	std::vector<BlockId>& post = cfg.rpo;
	post.clear();
	const BlockId entry = body.layout[0];
	cfg.flags[entry] |= BF_REACHABLE;
	cfg.dfs_index[entry] = 0;
	cfg.dfs_vertex.push_back(entry);
	cfg.dfs_parent.push_back(kNoId);
	stack.push_back(std::make_pair(entry, 0u));
	while (!stack.empty())
	{
		// The top block's next unvisited successor (its ranges read once
		// per resumption), else its postorder place.
		const BlockId b = stack.back().first;
		const uint32_t s0 = cfg.succ_first[b], succs = cfg.succ_first[b + 1] - s0;
		const uint32_t h0 = cfg.handler_first[b], total = succs + cfg.handler_first[b + 1] - h0;
		uint32_t k = stack.back().second;
		BlockId next = kNoId;
		while (k < total && next == kNoId)
		{
			const BlockId s = k < succs ? cfg.succs[s0 + k] : cfg.handlers[h0 + k - succs];
			++k;
			if ((cfg.flags[s] & BF_PLACED) != 0 && (cfg.flags[s] & BF_REACHABLE) == 0)
			{
				cfg.flags[s] |= BF_REACHABLE;
				cfg.dfs_index[s] = static_cast<uint32_t>(cfg.dfs_vertex.size());
				cfg.dfs_vertex.push_back(s);
				cfg.dfs_parent.push_back(cfg.dfs_index[b]);
				next = s;
			}
		}
		if (next == kNoId)
		{
			post.push_back(b);
			stack.pop_back();
			continue;
		}
		stack.back().second = k;
		stack.push_back(std::make_pair(next, 0u));
	}
	std::reverse(cfg.rpo.begin(), cfg.rpo.end());
	cfg.rpo_index.assign(n, kNoId);
	for (uint32_t i = 0; i < cfg.rpo.size(); ++i)
		cfg.rpo_index[cfg.rpo[i]] = i;
}

// Dominator intersection over RPO numbers (Cooper, Harvey and Kennedy).
BlockId intersect(const Cfg& cfg, BlockId a, BlockId b)
{
	while (a != b)
	{
		while (cfg.rpo_index[a] > cfg.rpo_index[b])
			a = cfg.idom[a];
		while (cfg.rpo_index[b] > cfg.rpo_index[a])
			b = cfg.idom[b];
	}
	return a;
}

// Graphs up to this many reachable blocks take the iterative
// intersection (its walks are bounded by the block count squared per
// pass); larger ones Lengauer and Tarjan.
const uint32_t kIterativeDominatorBlocks = 32;

void build_dominators(Cfg& cfg)
{
	const uint32_t n = cfg.block_count;
	cfg.idom.assign(n, kNoId);
	if (cfg.rpo.size() <= 1)
		return;
	// Predecessors over both edge kinds: the ordinary ones the edges
	// already hold, and the handler edges' (rare; unreachable sources are
	// skipped below, and the immediate dominators do not depend on the
	// order predecessors are met in).
	// (The vectors persist for their capacity: each is assigned before use.)
	static std::vector<uint32_t> hfirst, hall;
	hfirst.clear();
	if (!cfg.handlers.empty())
	{
		hfirst.assign(n + 1, 0);
		for (BlockId b : cfg.rpo)
			for (uint32_t k = cfg.handler_first[b]; k < cfg.handler_first[b + 1]; ++k)
				++hfirst[cfg.handlers[k] + 1];
		for (uint32_t b = 0; b < n; ++b)
			hfirst[b + 1] += hfirst[b];
		hall.assign(hfirst[n], 0);
		static std::vector<uint32_t> fill;
		fill.assign(hfirst.begin(), hfirst.end() - 1);
		for (BlockId b : cfg.rpo)
			for (uint32_t k = cfg.handler_first[b]; k < cfg.handler_first[b + 1]; ++k)
				hall[fill[cfg.handlers[k]]++] = b;
	}
	const BlockId entry = cfg.rpo[0];
	if (cfg.rpo.size() <= kIterativeDominatorBlocks)
	{
		cfg.idom[entry] = entry;
		for (bool changed = true; changed;)
		{
			changed = false;
			for (uint32_t i = 1; i < cfg.rpo.size(); ++i)
			{
				const BlockId b = cfg.rpo[i];
				BlockId dom = kNoId;
				for (uint32_t k = cfg.pred_first[b]; k < cfg.pred_first[b + 1]; ++k)
					if (cfg.idom[cfg.preds[k]] != kNoId)
						dom = dom == kNoId ? cfg.preds[k] : intersect(cfg, cfg.preds[k], dom);
				for (uint32_t k = hfirst.empty() ? 0 : hfirst[b]; k < (hfirst.empty() ? 0 : hfirst[b + 1]); ++k)
					if (cfg.idom[hall[k]] != kNoId)
						dom = dom == kNoId ? hall[k] : intersect(cfg, hall[k], dom);
				if (dom != cfg.idom[b])
				{
					cfg.idom[b] = dom;
					changed = true;
				}
			}
		}
		cfg.idom[entry] = kNoId;
		return;
	}
	// Lengauer and Tarjan with path compression, O(edges log blocks) (the
	// iterative intersection walk is quadratic on a long chain feeding one
	// merge): a depth-first preorder over both edge kinds, semidominators
	// by EVAL over the linked forest, then immediate dominators.
	const std::vector<uint32_t>& number = cfg.dfs_index;
	const std::vector<BlockId>& vertex = cfg.dfs_vertex;
	const std::vector<uint32_t>& parent = cfg.dfs_parent;
	const uint32_t count = static_cast<uint32_t>(vertex.size());
	static std::vector<uint32_t> semi, label, ancestor, idom, bucket, next, chain;
	semi.assign(count, 0);
	label.assign(count, 0);
	ancestor.assign(count, kNoId);
	idom.assign(count, 0);
	bucket.assign(count, kNoId);
	next.assign(count, kNoId);
	chain.clear();
	for (uint32_t v = 0; v < count; ++v)
		semi[v] = label[v] = v;
	auto eval = [&](uint32_t v) {
		if (ancestor[v] == kNoId)
			return v;
		chain.clear();
		for (uint32_t x = v; ancestor[ancestor[x]] != kNoId; x = ancestor[x])
			chain.push_back(x);
		for (size_t j = chain.size(); j-- > 0;)
		{
			const uint32_t y = chain[j], a = ancestor[y];
			if (semi[label[a]] < semi[label[y]])
				label[y] = label[a];
			ancestor[y] = ancestor[a];
		}
		return label[v];
	};
	for (uint32_t w = count; w-- > 1;)
	{
		const BlockId b = vertex[w];
		auto meet = [&](BlockId p) {
			if (number[p] == kNoId)
				return;
			const uint32_t u = eval(number[p]);
			if (semi[u] < semi[w])
				semi[w] = semi[u];
		};
		for (uint32_t k = cfg.pred_first[b]; k < cfg.pred_first[b + 1]; ++k)
			meet(cfg.preds[k]);
		for (uint32_t k = hfirst.empty() ? 0 : hfirst[b]; k < (hfirst.empty() ? 0 : hfirst[b + 1]); ++k)
			meet(hall[k]);
		next[w] = bucket[semi[w]];
		bucket[semi[w]] = w;
		const uint32_t p = parent[w];
		ancestor[w] = p;
		for (uint32_t v = bucket[p]; v != kNoId; v = next[v])
		{
			const uint32_t u = eval(v);
			idom[v] = semi[u] < semi[v] ? u : p;
		}
		bucket[p] = kNoId;
	}
	for (uint32_t w = 1; w < count; ++w)
	{
		if (idom[w] != semi[w])
			idom[w] = idom[idom[w]];
		cfg.idom[vertex[w]] = vertex[idom[w]];
	}
}

void build_intervals(Cfg& cfg)
{
	const uint32_t n = cfg.block_count;
	cfg.dom_in.assign(n, 0);
	cfg.dom_out.assign(n, 0);
	if (cfg.rpo.empty())
		return;
	DomChildren& tree = cfg.tree;
	build_dom_children(cfg, tree);
	uint32_t clock = 0;
	std::vector<std::pair<BlockId, uint32_t>>& stack = cfg.scratch_stack;
	stack.assign(1, std::make_pair(cfg.rpo[0], 0u));
	cfg.dom_in[cfg.rpo[0]] = clock++;
	while (!stack.empty())
	{
		const BlockId b = stack.back().first;
		const uint32_t k = stack.back().second++;
		if (tree.first[b] + k >= tree.first[b + 1])
		{
			cfg.dom_out[b] = clock++;
			stack.pop_back();
			continue;
		}
		const BlockId c = tree.children[tree.first[b] + k];
		cfg.dom_in[c] = clock++;
		stack.push_back(std::make_pair(c, 0u));
	}
}

} // namespace

void build_cfg_light(const Program& program, const FunctionBody& body, Cfg& cfg, bool no_eh)
{
	const uint32_t n = static_cast<uint32_t>(body.blocks.size());
	cfg.block_count = n;
	cfg.succ_first.assign(n + 1, 0);
	cfg.handler_first.assign(n + 1, 0);
	cfg.succs.clear();
	cfg.succs.reserve(2 * static_cast<size_t>(n)); // (most blocks branch at most two ways)
	cfg.handlers.clear();
	cfg.flags.assign(n, 0);
	for (const CodeLabel& label : body.code_labels)
		cfg.flags[label.block] |= BF_ADDRESS;
	cfg.rpo.clear();
	build_edges(program, body, cfg, no_eh);
	build_order(body, cfg);
}

void complete_cfg(Cfg& cfg)
{
	build_dominators(cfg);
	build_intervals(cfg);
}

void build_cfg(const Program& program, const FunctionBody& body, Cfg& cfg, bool no_eh)
{
	build_cfg_light(program, body, cfg, no_eh);
	complete_cfg(cfg);
}

void build_cfg_edges(const FunctionBody& body, const std::vector<BlockId>& placed,
	const std::vector<std::pair<BlockId, BlockId>>& edges, Cfg& cfg)
{
	const uint32_t n = static_cast<uint32_t>(body.blocks.size());
	cfg.block_count = n;
	cfg.flags.assign(n, 0);
	for (BlockId block : placed)
		cfg.flags[block] = BF_PLACED;
	cfg.handler_first.assign(n + 1, 0);
	cfg.handlers.clear();
	cfg.succ_first.assign(n + 1, 0);
	cfg.pred_first.assign(n + 1, 0);
	for (const auto& edge : edges)
	{
		++cfg.succ_first[edge.first + 1];
		++cfg.pred_first[edge.second + 1];
	}
	for (uint32_t b = 0; b < n; ++b)
	{
		cfg.succ_first[b + 1] += cfg.succ_first[b];
		cfg.pred_first[b + 1] += cfg.pred_first[b];
	}
	cfg.succs.resize(edges.size());
	cfg.preds.resize(edges.size());
	cfg.scratch = cfg.succ_first;
	for (const auto& edge : edges)
		cfg.succs[cfg.scratch[edge.first]++] = edge.second;
	cfg.scratch = cfg.pred_first;
	for (const auto& edge : edges)
		cfg.preds[cfg.scratch[edge.second]++] = edge.first;
	build_order(body, cfg);
	complete_cfg(cfg);
}

void build_dom_children(const Cfg& cfg, DomChildren& out)
{
	const uint32_t n = cfg.block_count;
	out.first.assign(n + 1, 0);
	for (BlockId b : cfg.rpo)
		if (cfg.idom[b] != kNoId)
			++out.first[cfg.idom[b] + 1];
	for (uint32_t b = 0; b < n; ++b)
		out.first[b + 1] += out.first[b];
	out.children.assign(out.first[n], 0);
	// Each child at its parent's cursor, first[] (which ends at the next
	// range's start and shifts back after).
	for (BlockId b : cfg.rpo)
		if (cfg.idom[b] != kNoId)
			out.children[out.first[cfg.idom[b]]++] = b;
	for (uint32_t b = n; b > 0; --b)
		out.first[b] = out.first[b - 1];
	out.first[0] = 0;
}

InstId first_handler_exit(const Program& program, const FunctionBody& body, const Cfg& cfg, BlockId block)
{
	if (cfg.handler_first[block] == cfg.handler_first[block + 1])
		return kNoId;
	bool opened = false;
	for (InstId i = body.blocks[block].first; i != kNoId; i = body.instructions[i].next)
	{
		const Instruction& inst = body.instructions[i];
		if ((inst.op == Opcode::EhTry || inst.op == Opcode::EhCleanup) && inst.ops[0].is(ValueKind::Block))
			opened = true;
		else if (opened && may_unwind(program, inst))
			return i;
	}
	return kNoId;
}

void find_handler_reached(const Cfg& cfg, std::vector<uint8_t>& reached)
{
	reached.assign(cfg.block_count, 0);
	std::vector<BlockId> work(cfg.handlers.begin(), cfg.handlers.end());
	for (BlockId b : work)
		reached[b] = 1;
	while (!work.empty())
	{
		const BlockId b = work.back();
		work.pop_back();
		auto visit = [&](BlockId s) {
			if (reached[s] == 0)
			{
				reached[s] = 1;
				work.push_back(s);
			}
		};
		for (uint32_t k = cfg.succ_first[b]; k < cfg.succ_first[b + 1]; ++k)
			visit(cfg.succs[k]);
		for (uint32_t k = cfg.handler_first[b]; k < cfg.handler_first[b + 1]; ++k)
			visit(cfg.handlers[k]);
	}
}

void find_handler_readers(
	const FunctionBody& body, const Cfg& cfg, const std::vector<uint8_t>& reached, std::vector<BlockId>& reader)
{
	reader.assign(body.temps.size(), kNoId);
	auto read = [&](const Value& v, BlockId b) {
		if (v.is(ValueKind::Temp))
			reader[v.index] = reader[v.index] == kNoId || reader[v.index] == b ? b : kSeveralBlocks;
	};
	// (Phis lead their blocks: a block no handler reaches is read up to them.)
	for (BlockId b : body.layout)
		for (InstId i = body.blocks[b].first; i != kNoId; i = body.instructions[i].next)
		{
			const Instruction& inst = body.instructions[i];
			if (inst.op != Opcode::Phi)
			{
				if (reached[b] == 0)
					break;
				for_each_operand(body, inst, [&](const Value& v) { read(v, b); });
				continue;
			}
			for (uint32_t k = 0; k + 1 < inst.extra_count; k += 2)
			{
				const BlockId from = body.operands[inst.extra_first + k].index;
				if (from < cfg.block_count && reached[from] != 0)
					read(body.operands[inst.extra_first + k + 1], from);
			}
		}
}

void map_instruction_blocks(const FunctionBody& body, std::vector<BlockId>& block_of)
{
	block_of.assign(body.instructions.size(), kNoId);
	for (BlockId b : body.layout)
		for (InstId i = body.blocks[b].first; i != kNoId; i = body.instructions[i].next)
			block_of[i] = b;
}

void count_uses(const FunctionBody& body, std::vector<uint32_t>& uses)
{
	uses.assign(body.temps.size(), 0);
	for (BlockId b : body.layout)
		for (InstId i = body.blocks[b].first; i != kNoId; i = body.instructions[i].next)
			for_each_operand(body, body.instructions[i], [&](const Value& v) {
				if (v.is(ValueKind::Temp))
					++uses[v.index];
			});
}

InstId append_instruction(FunctionBody& body, const Instruction& inst)
{
	body.instructions.push_back(inst);
	body.instructions.back().next = kNoId;
	return static_cast<InstId>(body.instructions.size() - 1);
}

void copy_argument_facts(FunctionBody& body, const FunctionBody& from, InstId source, InstId copy)
{
	// (Indexes: `from` may be `body`.)
	const std::vector<ArgumentFacts>& table = from.argument_facts;
	size_t k = static_cast<size_t>(std::lower_bound(table.begin(), table.end(), source,
									   [](const ArgumentFacts& entry, InstId call) { return entry.call < call; }) -
		table.begin());
	for (; k < from.argument_facts.size() && from.argument_facts[k].call == source; ++k)
	{
		ArgumentFacts entry = from.argument_facts[k];
		entry.call = copy;
		body.argument_facts.push_back(entry);
	}
}

TempId append_temp(FunctionBody& body, Type type, InstId def)
{
	Temp temp;
	temp.name = 0;
	temp.type = type;
	temp.def = def;
	temp.kind = TempKind::Plain;
	body.temps.push_back(temp);
	return static_cast<TempId>(body.temps.size() - 1);
}

Value integer_value(FunctionBody& body, Literal bits)
{
	return literal_value(body, ValueKind::Integer, TypeKind::Void, bits);
}

Value literal_value(FunctionBody& body, ValueKind kind, TypeKind float_kind, Literal bits)
{
	body.literals.push_back(bits);
	Value value = Value::make(kind, static_cast<uint32_t>(body.literals.size() - 1));
	value.float_kind = kind == ValueKind::Float ? float_kind : TypeKind::Void;
	return value;
}

BlockId append_block(FunctionBody& body, BlockKind kind)
{
	Block block;
	block.name = 0;
	block.first = kNoId;
	block.last = kNoId;
	block.kind = kind;
	body.blocks.push_back(block);
	return static_cast<BlockId>(body.blocks.size() - 1);
}

uint32_t append_operands(FunctionBody& body, const Value* values, uint32_t count)
{
	const uint32_t first = static_cast<uint32_t>(body.operands.size());
	for (uint32_t k = 0; k < count; ++k)
		body.operands.push_back(values[k]);
	return first;
}

void insert_after(FunctionBody& body, BlockId block, InstId after, InstId inst)
{
	Block& b = body.blocks[block];
	if (after == kNoId)
	{
		body.instructions[inst].next = b.first;
		b.first = inst;
		if (b.last == kNoId)
			b.last = inst;
		return;
	}
	body.instructions[inst].next = body.instructions[after].next;
	body.instructions[after].next = inst;
	if (b.last == after)
		b.last = inst;
}

void materialize_call_target(FunctionBody& body, BlockId block, InstId previous, InstId id, Value address)
{
	const Instruction& call = body.instructions[id];
	const Type pointer = body.temps[call.ops[0].index].type;
	Instruction constant = make_instruction(Opcode::Const, pointer);
	constant.ops[0] = address;
	constant.location = call.location;
	const InstId definition = append_instruction(body, constant);
	const TempId target = append_temp(body, pointer, definition);
	body.instructions[definition].result = target;
	insert_after(body, block, previous, definition);
	body.instructions[id].ops[0] = Value::temp(target);
}

void unlink_after(FunctionBody& body, BlockId block, InstId prev, InstId inst)
{
	Block& b = body.blocks[block];
	const InstId next = body.instructions[inst].next;
	if (prev == kNoId)
		b.first = next;
	else
		body.instructions[prev].next = next;
	if (b.last == inst)
		b.last = prev;
	body.instructions[inst].next = kNoId;
}

InstId previous_in_block(const FunctionBody& body, BlockId block, InstId inst)
{
	InstId prev = kNoId;
	for (InstId i = body.blocks[block].first; i != inst; i = body.instructions[i].next)
		prev = i;
	return prev;
}

Value phi_input(FunctionBody& body, Type type, Value value)
{
	if (!type.is_float() || !value.is(ValueKind::Integer))
		return value;
	const Literal bits = body.literals[value.index];
	const __int128 v = static_cast<__int128>((static_cast<unsigned __int128>(bits.high) << 64) | bits.low);
	return literal_value(body, ValueKind::Float, type.kind(), float_literal(type.kind(), static_cast<long double>(v)));
}

void remove_phi_incoming(FunctionBody& body, BlockId block, BlockId pred)
{
	for (InstId i = body.blocks[block].first; i != kNoId; i = body.instructions[i].next)
	{
		Instruction& phi = body.instructions[i];
		if (phi.op != Opcode::Phi)
			break;
		Value* pairs = &body.operands[phi.extra_first];
		for (uint32_t k = 0; k < phi.extra_count; k += 2)
		{
			if (pairs[k].index != pred)
				continue;
			for (uint32_t j = k + 2; j < phi.extra_count; ++j)
				pairs[j - 2] = pairs[j];
			phi.extra_count -= 2;
			break;
		}
	}
}

void rename_phi_incoming(FunctionBody& body, BlockId block, BlockId from, BlockId to)
{
	for (InstId i = body.blocks[block].first; i != kNoId; i = body.instructions[i].next)
	{
		Instruction& phi = body.instructions[i];
		if (phi.op != Opcode::Phi)
			break;
		for (uint32_t k = 0; k < phi.extra_count; k += 2)
			if (body.operands[phi.extra_first + k].index == from)
				body.operands[phi.extra_first + k].index = to;
	}
}

Value phi_incoming(const FunctionBody& body, const Instruction& phi, BlockId pred)
{
	for (uint32_t k = 0; k < phi.extra_count; k += 2)
		if (body.operands[phi.extra_first + k].index == pred)
			return body.operands[phi.extra_first + k + 1];
	return Value::none();
}

namespace {

// Index instructions followed from an access's address to its pointer.
const unsigned kAccessIndexDepth = 8;

} // namespace

Value accessed_pointer(const FunctionBody& body, Value address)
{
	for (unsigned depth = 0; depth < kAccessIndexDepth; ++depth)
	{
		if (!address.is(ValueKind::Temp) || address.index < body.parameter_count ||
			body.temps[address.index].def == kNoId)
			break;
		const Instruction& def = body.instructions[body.temps[address.index].def];
		if (def.op != Opcode::Index ||
			(def.index_bounds() != IndexBounds::InBounds && !def.ops[1].is(ValueKind::Integer)))
			break;
		address = def.ops[0];
	}
	return address;
}

void replace_all_uses(FunctionBody& body, TempId from, Value to)
{
	for (BlockId b : body.layout)
		for (InstId i = body.blocks[b].first; i != kNoId; i = body.instructions[i].next)
			for_each_operand(body, body.instructions[i], [&](Value& v) {
				if (v.is(ValueKind::Temp) && v.index == from)
					v = to;
			});
}

namespace {

struct NameHash
{
	size_t operator()(NameId name) const { return name; }
};

// Whether an entity's name is its spelling (not when it has a presentation
// kind: lowir/local_kinds.h).
bool explicit_name(const Temp& temp)
{
	return temp.name != 0 && temp.kind == TempKind::Plain;
}
bool explicit_name(const Slot& slot)
{
	return slot.name != 0 && slot.kind == SlotKind::Plain;
}
bool explicit_name(const Block& block)
{
	return block.name != 0 && block.kind == BlockKind::Plain;
}

// Keeps one kind of a body's explicit names distinct: a later entity
// repeating an earlier one's loses it (and prints by id; the writer keeps
// unnamed entities' spellings free of explicit names, lowir/local_names.h).
// The first `fixed` entities (parameters, which the signature also prints)
// keep theirs. O(entities), in a map sized by the body.
template<typename Entity>
void unique_names(std::vector<Entity>& entities, uint32_t fixed, FlatMap<NameId, uint8_t, NameHash>& marks)
{
	marks.clear();
	for (uint32_t i = 0; i < entities.size(); ++i)
	{
		if (!explicit_name(entities[i]))
			continue;
		if (marks.find(entities[i].name) == nullptr)
			marks.insert(entities[i].name, 1);
		else if (i >= fixed)
			entities[i].name = 0;
	}
}

void remap_debug_slots(DebugFunction& debug, const std::vector<uint32_t>& slot_map)
{
	auto out = debug.locals.begin();
	for (DebugLocal local : debug.locals)
	{
		local.slot = slot_map[local.slot];
		if (local.slot != kNoId)
			*out++ = local;
	}
	debug.locals.erase(out, debug.locals.end());
}

} // namespace

void compact_body(Program& program, SymbolId symbol, FunctionBody& body)
{
	const uint32_t parameters = body.parameter_count;
	std::vector<InstId> inst_map(body.instructions.size(), kNoId);
	std::vector<TempId> temp_map(body.temps.size(), kNoId);
	std::vector<uint32_t> slot_map(body.slots.size(), kNoId);
	std::vector<uint32_t> block_map(body.blocks.size(), kNoId);
	std::vector<uint32_t> literal_map(body.literals.size(), kNoId);
	FunctionBody out;
	out.parameter_count = parameters;
	for (TempId t = 0; t < parameters; ++t)
	{
		temp_map[t] = t;
		out.temps.push_back(body.temps[t]);
	}
	for (BlockId b : body.layout)
	{
		block_map[b] = static_cast<uint32_t>(out.blocks.size());
		Block block = body.blocks[b];
		block.first = block.last = kNoId;
		out.blocks.push_back(block);
		out.layout.push_back(block_map[b]);
	}
	auto map_value = [&](Value v) {
		switch (v.kind)
		{
		case ValueKind::Temp:
			v.index = temp_map[v.index];
			break;
		case ValueKind::Block:
			v.index = block_map[v.index];
			break;
		case ValueKind::Slot:
			if (slot_map[v.index] == kNoId)
			{
				slot_map[v.index] = static_cast<uint32_t>(out.slots.size());
				out.slots.push_back(body.slots[v.index]);
			}
			v.index = slot_map[v.index];
			break;
		case ValueKind::Integer:
		case ValueKind::Float:
			if (literal_map[v.index] == kNoId)
			{
				literal_map[v.index] = static_cast<uint32_t>(out.literals.size());
				out.literals.push_back(body.literals[v.index]);
			}
			v.index = literal_map[v.index];
			break;
		default:
			break;
		}
		return v;
	};
	// Results first, so phi operands naming later definitions map (the
	// counts size the new arrays).
	uint32_t instructions = 0, temps = parameters, operands = 0;
	for (BlockId b : body.layout)
		for (InstId i = body.blocks[b].first; i != kNoId; i = body.instructions[i].next)
		{
			const Instruction& inst = body.instructions[i];
			inst_map[i] = instructions++;
			if (inst.result != kNoId)
				temp_map[inst.result] = temps++;
			operands += inst.extra_count;
		}
	out.instructions.reserve(instructions);
	out.temps.reserve(temps);
	out.operands.reserve(operands);
	for (BlockId b : body.layout)
	{
		Block& block = out.blocks[block_map[b]];
		for (InstId i = body.blocks[b].first; i != kNoId; i = body.instructions[i].next)
		{
			Instruction inst = body.instructions[i];
			if (inst.result != kNoId)
			{
				Temp temp = body.temps[inst.result];
				temp.def = inst_map[i];
				out.temps.push_back(temp);
				inst.result = temp_map[inst.result];
			}
			for (Value& v : inst.ops)
				v = map_value(v);
			const uint32_t first = static_cast<uint32_t>(out.operands.size());
			for (uint32_t k = 0; k < inst.extra_count; ++k)
				out.operands.push_back(map_value(body.operands[inst.extra_first + k]));
			inst.extra_first = inst.extra_count != 0 ? first : 0;
			inst.next = kNoId;
			if (block.first == kNoId)
				block.first = inst_map[i];
			else
				out.instructions[block.last].next = inst_map[i];
			block.last = inst_map[i];
			out.instructions.push_back(inst);
		}
	}
	for (CodeLabel& label : body.code_labels)
		label.block = block_map[label.block];
	out.locations.swap(body.locations);
	out.argument_facts.swap(body.argument_facts);
	for (ArgumentFacts& classes : out.argument_facts)
		classes.call = classes.call < inst_map.size() ? inst_map[classes.call] : kNoId;
	std::vector<ArgumentFacts> kept;
	for (const ArgumentFacts& classes : out.argument_facts)
		if (classes.call != kNoId)
			kept.push_back(classes);
	// Renumbered in layout order (an inlined or cloned call may now come
	// before older ones): back in instruction order.
	std::stable_sort(
		kept.begin(), kept.end(), [](const ArgumentFacts& a, const ArgumentFacts& b) { return a.call < b.call; });
	out.argument_facts.swap(kept);
	// Slots nothing names any more are dropped; their storage was unused.
	if (program.debug && symbol < program.debug->functions.size())
		remap_debug_slots(program.debug->functions[symbol], slot_map);
	FlatMap<NameId, uint8_t, NameHash> marks;
	unique_names(out.temps, parameters, marks);
	unique_names(out.slots, 0, marks);
	unique_names(out.blocks, 0, marks);
	body.temps.swap(out.temps);
	body.slots.swap(out.slots);
	body.blocks.swap(out.blocks);
	body.layout.swap(out.layout);
	body.instructions.swap(out.instructions);
	body.operands.swap(out.operands);
	body.literals.swap(out.literals);
	body.locations.swap(out.locations);
	body.argument_facts.swap(out.argument_facts);
}

bool constant_contents(const Program& program, SymbolId symbol, const std::vector<uint8_t>* unwritten)
{
	const Symbol& s = program.symbols[symbol];
	return s.kind == SymbolKind::GlobalDefinition && (s.metadata.flags & SF_REPLACEABLE) == 0 &&
		(s.metadata.storage == ir_model::GSM_READONLY ||
			(unwritten != nullptr && symbol < unwritten->size() && (*unwritten)[symbol] != 0));
}

void find_unwritten_globals(
	const Program& program, std::vector<uint8_t>& unwritten, SymbolId skip_function, const std::vector<uint8_t>* skip)
{
	const SymbolId symbols = static_cast<SymbolId>(program.symbols.size());
	unwritten.assign(symbols, 0);
	for (SymbolId s = 0; s < symbols; ++s)
	{
		const Symbol& symbol = program.symbols[s];
		unwritten[s] = symbol.kind == SymbolKind::GlobalDefinition &&
				symbol.metadata.binding == ir_model::SBM_INTERNAL && symbol.metadata.storage == ir_model::GSM_DEFAULT &&
				(symbol.metadata.flags & SF_REPLACEABLE) == 0
			? 1
			: 0;
	}
	// An object alias exposes its target to other translation units, even
	// when that target's own object binding is internal.
	for (const ObjectAlias& alias : program.aliases)
		unwritten[alias.target] = 0;

	// Another global's data holding the address.
	for (SymbolId s = 0; s < symbols; ++s)
	{
		const Symbol& symbol = program.symbols[s];
		if (symbol.kind != SymbolKind::GlobalDefinition)
			continue;
		const Global& g = program.globals[symbol.detail];
		if (g.init == GlobalInit::Address && g.address < symbols && g.address != s)
			unwritten[g.address] = 0;
		if (g.init == GlobalInit::Data)
			for (uint32_t k = 0; k < g.item_count; ++k)
			{
				const DataItem& item = program.data_items[g.first_item + k];
				if (item.has_address() && item.address < symbols && item.address != s)
					unwritten[item.address] = 0;
			}
	}
	// Each body: the values carrying a candidate's address (from `addr`,
	// through index, copy and phi, and private slots), then every use of
	// one, which must read through it.
	std::vector<SymbolId> carried, held;
	std::vector<uint8_t> taken;
	for (SymbolId f = 0; f < symbols; ++f)
	{
		const Symbol& symbol = program.symbols[f];
		if (symbol.kind != SymbolKind::FunctionDefinition || program.functions[symbol.detail].body == nullptr)
			continue;
		const FunctionBody& body = *program.functions[symbol.detail].body;
		const SymbolId kConflict = kNoId - 1;
		carried.assign(body.temps.size(), kNoId);
		held.assign(body.slots.size(), kNoId);
		taken.assign(body.slots.size(), 0);
		auto candidate = [&](Value v) -> SymbolId {
			if (v.is(ValueKind::Symbol))
				return v.index < symbols && unwritten[v.index] ? v.index : kNoId;
			if (v.is(ValueKind::Temp) && v.index < carried.size() && carried[v.index] != kConflict)
				return carried[v.index];
			return kNoId;
		};
		auto carry = [&](TempId t, SymbolId s, bool& changed) {
			if (t == kNoId || s == kNoId || carried[t] == s || carried[t] == kConflict)
				return;
			if (carried[t] != kNoId)
			{
				unwritten[carried[t]] = 0;
				unwritten[s] = 0;
				carried[t] = kConflict;
			}
			else
				carried[t] = s;
			changed = true;
		};
		// A private slot a candidate's address is stored in (two stored
		// there leave both written).
		auto hold = [&](SlotId slot, SymbolId s, bool& changed) {
			SymbolId& h = held[slot];
			if (s == kNoId || h == s || h == kConflict)
				return;
			if (h != kNoId)
			{
				unwritten[h] = unwritten[s] = 0;
				h = kConflict;
			}
			else
				h = s;
			changed = true;
		};
		for (BlockId b : body.layout)
			for (InstId i = body.blocks[b].first; i != kNoId; i = body.instructions[i].next)
			{
				const Instruction& inst = body.instructions[i];
				const bool direct = (inst.op == Opcode::Load && inst.ops[0].is(ValueKind::Slot)) ||
					(inst.op == Opcode::Store && inst.ops[1].is(ValueKind::Slot) && !inst.ops[0].is(ValueKind::Slot));
				for_each_operand(body, inst, [&](const Value& v) {
					if (v.is(ValueKind::Slot) && !direct)
						taken[v.index] = 1;
				});
			}
		for (unsigned round = 0; round < 8; ++round)
		{
			bool changed = false;
			for (BlockId b : body.layout)
				for (InstId i = body.blocks[b].first; i != kNoId; i = body.instructions[i].next)
				{
					const Instruction& inst = body.instructions[i];
					switch (inst.op)
					{
					case Opcode::Addr:
					case Opcode::Copy:
					case Opcode::Convert:
						carry(inst.result, candidate(inst.ops[0]), changed);
						break;
					case Opcode::Index:
					case Opcode::Binary:
						carry(inst.result, candidate(inst.ops[0]), changed);
						carry(inst.result, candidate(inst.ops[1]), changed);
						break;
					case Opcode::Phi:
						for (uint32_t k = 1; k < inst.extra_count; k += 2)
							carry(inst.result, candidate(body.operands[inst.extra_first + k]), changed);
						break;
					case Opcode::Store:
						if (inst.ops[1].is(ValueKind::Slot) && !taken[inst.ops[1].index])
							hold(inst.ops[1].index, candidate(inst.ops[0]), changed);
						break;
					case Opcode::Load:
						if (inst.ops[0].is(ValueKind::Slot) && held[inst.ops[0].index] != kNoId &&
							held[inst.ops[0].index] != kConflict)
							carry(inst.result, held[inst.ops[0].index], changed);
						break;
					default:
						break;
					}
				}
			if (!changed)
				break;
		}
		for (BlockId b : body.layout)
			for (InstId i = body.blocks[b].first; i != kNoId; i = body.instructions[i].next)
			{
				const Instruction& inst = body.instructions[i];
				if (f == skip_function && i < skip->size() && (*skip)[i] != 0)
					continue;
				uint32_t position = 0;
				for_each_operand(body, inst, [&](const Value& v) {
					const uint32_t at = position++;
					const SymbolId s = candidate(v);
					if (s == kNoId)
						return;
					bool reads = false;
					switch (inst.op)
					{
					case Opcode::Load: // the address read through
					case Opcode::Compare:
					case Opcode::Addr: // the carriers (their results are checked in turn)
					case Opcode::Copy:
					case Opcode::Convert:
					case Opcode::Index:
					case Opcode::Binary:
					case Opcode::Phi:
						reads = true;
						break;
					case Opcode::CopyObject:
						reads = at == 0; // the source
						break;
					case Opcode::Store:
						reads = at == 0 && inst.ops[1].is(ValueKind::Slot) && !taken[inst.ops[1].index];
						break;
					default:
						break;
					}
					if (!reads)
						unwritten[s] = 0;
				});
			}
	}
}

void find_sealed_globals(const Program& program, std::vector<uint8_t>& sealed)
{
	const SymbolId symbols = static_cast<SymbolId>(program.symbols.size());
	sealed.assign(symbols, 0);
	bool any = false;
	for (SymbolId s = 0; s < symbols; ++s)
	{
		const Symbol& symbol = program.symbols[s];
		const SymbolMetadata& m = symbol.metadata;
		sealed[s] = symbol.kind == SymbolKind::GlobalDefinition && m.binding == ir_model::SBM_INTERNAL &&
				m.storage == ir_model::GSM_DEFAULT && m.role == ir_model::SR_NONE &&
				(m.flags & (SF_KEEP_ALIAS | SF_OBJECT_ROOT | SF_REPLACEABLE)) == 0 && m.section == 0 &&
				m.tls_for == kNoId
			? 1
			: 0;
		any = any || sealed[s] != 0;
	}
	if (!any)
	{
		sealed.clear();
		return;
	}
	for (const ObjectAlias& alias : program.aliases)
		if (alias.target < symbols)
			sealed[alias.target] = 0;
	// A global's data holding the address (its own too: a load reads it).
	for (SymbolId s = 0; s < symbols; ++s)
	{
		const Symbol& symbol = program.symbols[s];
		if (symbol.kind != SymbolKind::GlobalDefinition)
			continue;
		const Global& g = program.globals[symbol.detail];
		if (g.init == GlobalInit::Address && g.address < symbols)
			sealed[g.address] = 0;
		if (g.init == GlobalInit::Data)
			for (uint32_t k = 0; k < g.item_count; ++k)
			{
				const DataItem& item = program.data_items[g.first_item + k];
				if (item.has_address() && item.address < symbols)
					sealed[item.address] = 0;
			}
	}
	// Each body: every use of a candidate's name. Where the body makes such an
	// address a temporary at a literal distance (`addr`, a pointer copy, an
	// index by a literal), every use of those temporaries too.
	std::vector<SymbolId> carried;
	for (SymbolId f = 0; f < symbols; ++f)
	{
		const Symbol& symbol = program.symbols[f];
		if (symbol.kind != SymbolKind::FunctionDefinition || program.functions[symbol.detail].body == nullptr)
			continue;
		const FunctionBody& body = *program.functions[symbol.detail].body;
		const auto carrier = [&](const Instruction& inst) {
			return inst.result != kNoId &&
				(inst.op == Opcode::Addr || (inst.op == Opcode::Copy && inst.type.is_pointer()) ||
					(inst.op == Opcode::Index && inst.ops[1].is(ValueKind::Integer)));
		};
		const auto accessed = [](const Instruction& inst, uint32_t at) {
			return (inst.op == Opcode::Load && at == 0) || (inst.op == Opcode::Store && at == 1) ||
				(inst.op == Opcode::CopyObject && at < 2) || (inst.op == Opcode::ZeroInit && at == 0);
		};
		bool carries = false;
		for (BlockId b : body.layout)
			for (InstId i = body.blocks[b].first; i != kNoId; i = body.instructions[i].next)
			{
				const Instruction& inst = body.instructions[i];
				uint32_t position = 0;
				for_each_operand(body, inst, [&](const Value& v) {
					const uint32_t at = position++;
					if (!v.is(ValueKind::Symbol) || v.index >= symbols || sealed[v.index] == 0 || accessed(inst, at))
						return;
					if (at == 0 && carrier(inst))
						carries = true;
					else
						sealed[v.index] = 0;
				});
			}
		if (!carries)
			continue;
		carried.assign(body.temps.size(), kNoId);
		const auto named = [&](Value v) -> SymbolId {
			if (v.is(ValueKind::Symbol))
				return v.index < symbols && sealed[v.index] != 0 ? v.index : kNoId;
			return v.is(ValueKind::Temp) && v.index < carried.size() ? carried[v.index] : kNoId;
		};
		// (A definition may follow its use in layout: until no round adds one.)
		for (bool changed = true; changed;)
		{
			changed = false;
			for (BlockId b : body.layout)
				for (InstId i = body.blocks[b].first; i != kNoId; i = body.instructions[i].next)
				{
					const Instruction& inst = body.instructions[i];
					if (!carrier(inst) || carried[inst.result] != kNoId)
						continue;
					const SymbolId s = named(inst.ops[0]);
					if (s == kNoId)
						continue;
					carried[inst.result] = s;
					changed = true;
				}
		}
		for (BlockId b : body.layout)
			for (InstId i = body.blocks[b].first; i != kNoId; i = body.instructions[i].next)
			{
				const Instruction& inst = body.instructions[i];
				const bool carries_on = carrier(inst);
				uint32_t position = 0;
				for_each_operand(body, inst, [&](const Value& v) {
					const uint32_t at = position++;
					if (!v.is(ValueKind::Temp) || v.index >= carried.size() || carried[v.index] == kNoId)
						return;
					if (!accessed(inst, at) && !(carries_on && at == 0))
						sealed[carried[v.index]] = 0;
				});
			}
	}
	// (No entry: the unit has no sealed global.)
	if (std::find(sealed.begin(), sealed.end(), 1) == sealed.end())
		sealed.clear();
}

static uint64_t data_item_start(uint64_t cursor, uint64_t alignment)
{
	const uint64_t align = std::min<uint64_t>(16, alignment);
	return (cursor + align - 1) & ~(align - 1);
}

static uint32_t seek_data_item(const Program& program, const Global& global, uint64_t want, uint64_t& at)
{
	return program.data_item_offsets.seek(global.first_item, global.item_count, want, at,
		[&](uint32_t i, uint64_t cursor) {
			const DataItem& item = program.data_items[global.first_item + i];
			if (item.kind == DataItemKind::Zero)
				return cursor + static_cast<uint64_t>(item.amount);
			const Type type = item.has_address() ? program.pointer_type() : item.type;
			return data_item_start(cursor, item.placement_alignment(type)) + storage_bytes(type);
		});
}

bool read_readonly_address(const Program& program, SymbolId symbol, int64_t offset,
	const std::vector<uint8_t>* unwritten, SymbolId& target, int64_t* addend)
{
	if (!constant_contents(program, symbol, unwritten) || offset < 0)
		return false;
	const Global& g = program.globals[program.symbols[symbol].detail];
	// A pointer object that holds one address.
	if (g.init == GlobalInit::Address)
	{
		if (offset != 0 || (g.addend != 0 && addend == nullptr) || g.address >= program.symbols.size())
			return false;
		target = g.address;
		if (addend != nullptr)
			*addend = g.addend;
		return true;
	}
	if (g.init != GlobalInit::Data)
		return false;
	const uint64_t want = static_cast<uint64_t>(offset);
	uint64_t at = 0;
	for (uint32_t i = seek_data_item(program, g, want, at); i < g.item_count && at <= want; ++i)
	{
		const DataItem& item = program.data_items[g.first_item + i];
		if (item.kind == DataItemKind::Zero)
		{
			at += static_cast<uint64_t>(item.amount);
			continue;
		}
		const Type t = item.has_address() ? program.pointer_type() : item.type;
		const uint64_t bytes = storage_bytes(t);
		at = data_item_start(at, item.placement_alignment(t));
		if (want == at)
		{
			if (!item.has_address() || (item.amount != 0 && addend == nullptr) ||
				item.address >= program.symbols.size())
				return false;
			target = item.address;
			if (addend != nullptr)
				*addend = item.amount;
			return true;
		}
		at += bytes;
	}
	return false;
}

// Whether a data item's literal is of its type's class (integer bits for an
// integer or pointer item, IEEE bits of the item's own format for a
// floating one), so its bytes are the literal's.
static bool item_bytes_known(const DataItem& item)
{
	if (item.kind != DataItemKind::Scalar)
		return false;
	if (item.constant.kind == ValueKind::Integer)
		return item.type.is_integer() || item.type.is_pointer();
	return item.constant.kind == ValueKind::Float && item.constant.float_kind == item.type.kind();
}

bool read_readonly_scalar(const Program& program, SymbolId symbol, int64_t offset, Type type, Constant& out,
	const std::vector<uint8_t>* unwritten)
{
	const Symbol& s = program.symbols[symbol];
	const bool floating = type.kind() == TypeKind::F32 || type.kind() == TypeKind::F64;
	if (!constant_contents(program, symbol, unwritten) || !(type.is_integer() || floating) || offset < 0)
		return false;
	const Global& g = program.globals[s.detail];
	const uint64_t want = static_cast<uint64_t>(offset), size = storage_bytes(type);
	out.kind = floating ? ValueKind::Float : ValueKind::Integer;
	out.float_kind = floating ? type.kind() : TypeKind::Void;
	out.bits = Literal{ 0, 0 };
	if (g.init == GlobalInit::Zero)
		return true;
	if (g.init == GlobalInit::Constant)
	{
		if (!g.typed || want != 0 || storage_bytes(g.type) != size || g.constant.kind != out.kind ||
			(floating ? g.constant.float_kind != type.kind() : !g.type.is_integer()))
			return false;
		out.bits = g.constant.bits;
		return true;
	}
	if (g.init != GlobalInit::Data || size == 0 || size > 16)
		return false;
	// The bytes of [want, want + size): every one inside an integer item
	// (little-endian) or a zero run.
	uint8_t bytes_of[16] = {};
	uint32_t covered = 0;
	uint64_t at = 0;
	for (uint32_t i = seek_data_item(program, g, want, at); i < g.item_count && at < want + size; ++i)
	{
		const DataItem& item = program.data_items[g.first_item + i];
		if (item.kind == DataItemKind::Zero)
		{
			const uint64_t end = at + static_cast<uint64_t>(item.amount);
			for (uint64_t b = at > want ? at : want; b < end && b < want + size; ++b)
				++covered; // zero
			at = end;
			continue;
		}
		const Type t = item.has_address() ? program.pointer_type() : item.type;
		const uint64_t bytes = storage_bytes(t);
		at = data_item_start(at, item.placement_alignment(t));
		if (want < at + bytes && want + size > at)
		{
			if (!item_bytes_known(item) || t.is_pointer())
				return false;
			for (uint64_t b = at > want ? at : want; b < at + bytes && b < want + size; ++b)
			{
				const uint64_t k = b - at;
				const uint64_t word = k < 8 ? item.constant.bits.low : item.constant.bits.high;
				bytes_of[b - want] = static_cast<uint8_t>(word >> (8 * (k % 8)));
				++covered;
			}
		}
		at += bytes;
	}
	if (covered != size)
		return false;
	for (uint64_t b = 0; b < size; ++b)
		(b < 8 ? out.bits.low : out.bits.high) |= static_cast<uint64_t>(bytes_of[b]) << (8 * (b % 8));
	return true;
}

uint64_t instruction_count(const FunctionBody& body)
{
	uint64_t count = 0;
	for (BlockId b : body.layout)
		for (InstId i = body.blocks[b].first; i != kNoId; i = body.instructions[i].next)
			++count;
	return count;
}

} // namespace opt
