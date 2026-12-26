#include "lowir_cfg.hpp"

#include <limits>
#include <string>
#include <utility>

namespace cxc { namespace gpu_compile {
namespace {

bool fail(std::string& error, const char* message)
{
    error = message;
    return false;
}

bool add_target(const lowir::FunctionBody& body,
                const std::vector<std::uint32_t>& dense,
                lowir::Value target,
                std::uint32_t from,
                std::vector<std::pair<std::uint32_t, std::uint32_t>>& edges,
                std::string& error)
{
    if (!target.is(lowir::ValueKind::Block) || target.index >= body.blocks.size())
        return fail(error, "CFG terminator has an invalid block destination");
    const std::uint32_t to = dense[target.index];
    if (to == LowirCfg::kNoDenseBlock)
        return fail(error, "CFG terminator targets an unplaced block");
    // Multiple switch cases (or both branch arms) may name the same block.
    for (const auto& edge : edges)
        if (edge.first == to && edge.second == from)
            return true;
    edges.push_back(std::pair<std::uint32_t, std::uint32_t>{to, from});
    return true;
}

} // namespace

Outcome<LowirCfg> lower_cfg(const lowir::FunctionBody& body)
{
    Outcome<LowirCfg> out;
    LowirCfg& cfg = out.value;
    const std::size_t block_count = body.blocks.size();
    if (body.layout.empty()) {
        out.error = "CFG requires at least one placed block";
        return out;
    }
    if (body.layout.size() >= LowirCfg::kNoDenseBlock ||
        block_count >= LowirCfg::kNoDenseBlock) {
        out.error = "CFG block count exceeds the supported id range";
        return out;
    }

    cfg.block_to_dense.assign(block_count, LowirCfg::kNoDenseBlock);
    cfg.block_ids.reserve(body.layout.size());
    for (std::uint32_t block : body.layout) {
        if (block >= block_count) {
            out.error = "CFG layout contains an invalid block id";
            return out;
        }
        if (cfg.block_to_dense[block] != LowirCfg::kNoDenseBlock) {
            out.error = "CFG layout contains a duplicate block id";
            return out;
        }
        cfg.block_to_dense[block] = static_cast<std::uint32_t>(cfg.block_ids.size());
        cfg.block_ids.push_back(block);
    }
    cfg.entry = 0;

    std::vector<std::pair<std::uint32_t, std::uint32_t>> edges;
    for (std::uint32_t from = 0; from < cfg.block_ids.size(); ++from) {
        const lowir::Block& block = body.blocks[cfg.block_ids[from]];
        if (block.last == lowir::kNoId || block.last >= body.instructions.size()) {
            out.error = "placed CFG block has no valid final instruction";
            return out;
        }
        const lowir::Instruction& term = body.instructions[block.last];
        switch (term.op) {
        case lowir::Opcode::Jump:
            if (!add_target(body, cfg.block_to_dense, term.ops[0], from, edges, out.error)) return out;
            break;
        case lowir::Opcode::Branch:
            if (!add_target(body, cfg.block_to_dense, term.ops[1], from, edges, out.error) ||
                !add_target(body, cfg.block_to_dense, term.ops[2], from, edges, out.error)) return out;
            break;
        case lowir::Opcode::Switch:
            if (!add_target(body, cfg.block_to_dense, term.ops[1], from, edges, out.error)) return out;
            if (static_cast<std::uint64_t>(term.extra_first) + term.extra_count > body.operands.size() ||
                term.extra_count % 2 != 0) {
                out.error = "switch terminator has invalid case operands";
                return out;
            }
            for (std::uint32_t i = 1; i < term.extra_count; i += 2)
                if (!add_target(body, cfg.block_to_dense,
                                body.operands[term.extra_first + i], from, edges, out.error)) return out;
            break;
        case lowir::Opcode::IndirectJump:
            out.error = "indirect jump destinations are unsupported by the CFG lowering";
            return out;
        default:
            // Return, Unreachable, and non-terminating block-ending calls
            // have no ordinary successor. Never infer a fallthrough edge.
            break;
        }
    }

    cfg.predecessor_offsets.assign(cfg.block_ids.size() + 1, 0);
    for (const auto& edge : edges) {
        if (cfg.predecessor_offsets[edge.first + 1] == UINT32_MAX) {
            out.error = "CFG predecessor count exceeds the supported id range";
            return out;
        }
        ++cfg.predecessor_offsets[edge.first + 1];
    }
    for (std::size_t i = 1; i < cfg.predecessor_offsets.size(); ++i) {
        if (cfg.predecessor_offsets[i] > UINT32_MAX - cfg.predecessor_offsets[i - 1]) {
            out.error = "CFG predecessor count exceeds the supported id range";
            return out;
        }
        cfg.predecessor_offsets[i] += cfg.predecessor_offsets[i - 1];
    }
    cfg.predecessors.resize(edges.size());
    std::vector<std::uint32_t> cursor(cfg.predecessor_offsets.begin(), cfg.predecessor_offsets.end() - 1);
    for (const auto& edge : edges)
        cfg.predecessors[cursor[edge.first]++] = edge.second;
    return out;
}

} } // namespace cxc::gpu_compile
