#include "lowir_liveness.hpp"
#include "lowir_cfg.hpp"

#include <algorithm>
#include <limits>
#include <unordered_set>
#include <utility>

namespace cxc { namespace gpu_compile {
namespace {

constexpr std::size_t kMaxTemps = 4096;
using Id = std::uint32_t;

struct BlockFacts {
    std::vector<Id> uses;
    std::vector<Id> defs;
};

struct EdgeFacts {
    std::vector<Id> phi_uses;
};

bool operand_range_valid(const lowir::FunctionBody& body,
                         const lowir::Instruction& inst)
{
    return inst.extra_first <= body.operands.size() &&
           inst.extra_count <= body.operands.size() - inst.extra_first;
}

bool terminal_supported(lowir::Opcode op)
{
    using O = lowir::Opcode;
    switch (op) {
    case O::Jump: case O::Branch: case O::Switch:
    case O::Return: case O::Unreachable: case O::Call:
        return true;
    default:
        return false;
    }
}

bool collect_facts(const lowir::FunctionBody& body, const LowirCfg& cfg,
                   std::vector<BlockFacts>& blocks, std::vector<EdgeFacts>& edges,
                   std::string& error)
{
    using O = lowir::Opcode;
    using K = lowir::ValueKind;
    std::vector<unsigned char> seen(body.instructions.size(), 0);
    std::vector<unsigned char> defined(body.temps.size(), 0);
    for (std::size_t i = 0; i < body.parameter_count; ++i) defined[i] = 1;
    for (std::size_t b = 0; b < cfg.block_ids.size(); ++b) {
        const auto& block = body.blocks[cfg.block_ids[b]];
        Id id = block.first;
        bool past_phi = false;
        std::unordered_set<Id> local_defs;
        for (;;) {
            if (id == lowir::kNoId || id >= body.instructions.size() || seen[id]) {
                error = "invalid or shared LowIR instruction chain";
                return false;
            }
            seen[id] = 1;
            const auto& inst = body.instructions[id];
            if (static_cast<unsigned>(inst.op) >= lowir::kOpcodeCount ||
                !operand_range_valid(body, inst)) {
                error = "invalid LowIR opcode or operand range";
                return false;
            }
            if (lowir::is_eh_marker(inst.op) || inst.op == O::Throw || inst.op == O::Resume ||
                inst.op == O::IndirectJump) {
                error = "exception or indirect control flow is unsupported by liveness";
                return false;
            }
            if ((id == block.last && !terminal_supported(inst.op)) ||
                (id != block.last && lowir::is_terminator(inst.op))) {
                error = "invalid LowIR block terminator";
                return false;
            }
            if (inst.result != lowir::kNoId) {
                if (inst.result >= body.temps.size() || defined[inst.result] ||
                    !lowir::defines_value(inst.op)) {
                    error = "invalid or duplicate LowIR temporary definition";
                    return false;
                }
                defined[inst.result] = 1;
            }
            if (inst.op == O::Phi) {
                if (past_phi || inst.result == lowir::kNoId || inst.extra_count % 2 != 0 ||
                    inst.extra_count == 0 || inst.ops[0].is(K::Temp) ||
                    inst.ops[1].is(K::Temp) || inst.ops[2].is(K::Temp)) {
                    error = "invalid LowIR phi instruction";
                    return false;
                }
                const Id first = cfg.predecessor_offsets[b];
                const Id end = cfg.predecessor_offsets[b + 1];
                if (inst.extra_count / 2 != end - first) {
                    error = "phi must have one operand per CFG predecessor";
                    return false;
                }
                std::unordered_set<Id> incoming;
                for (Id j = 0; j < inst.extra_count; j += 2) {
                    const auto pred = body.operands[inst.extra_first + j];
                    const auto val = body.operands[inst.extra_first + j + 1];
                    if (!pred.is(K::Block) || pred.index >= cfg.block_to_dense.size() ||
                        cfg.block_to_dense[pred.index] == LowirCfg::kNoDenseBlock ||
                        !incoming.insert(pred.index).second ||
                        val.is(K::Block) || val.is(K::None) ||
                        (val.is(K::Temp) && val.index >= body.temps.size())) {
                        error = "invalid phi predecessor or value";
                        return false;
                    }
                    const Id dense = cfg.block_to_dense[pred.index];
                    Id e = first;
                    while (e < end && cfg.predecessors[e] != dense) ++e;
                    if (e == end) {
                        error = "phi predecessor is not a CFG predecessor";
                        return false;
                    }
                    if (val.is(K::Temp)) edges[e].phi_uses.push_back(val.index);
                }
            } else {
                past_phi = true;
                auto use = [&](const lowir::Value& v) {
                    if (!v.is(K::Temp)) return true;
                    if (v.index >= body.temps.size()) return false;
                    if (!local_defs.count(v.index)) blocks[b].uses.push_back(v.index);
                    return true;
                };
                for (const auto& v : inst.ops) {
                    if (!use(v)) { error = "temporary operand out of range"; return false; }
                }
                for (Id j = 0; j < inst.extra_count; ++j) {
                    if (!use(body.operands[inst.extra_first + j])) {
                        error = "temporary operand out of range";
                        return false;
                    }
                }
            }
            if (inst.result != lowir::kNoId) {
                local_defs.insert(inst.result);
                blocks[b].defs.push_back(inst.result);
            }
            if (id == block.last) break;
            id = inst.next;
        }
    }
    return true;
}

void set_bit(std::uint64_t& word, Id id, std::size_t base)
{
    if (id >= base && id - base < 64)
        word |= std::uint64_t{1} << (id - base);
}

} // namespace

Outcome<LowirLiveness> analyze_lowir_liveness(const lowir::FunctionBody& body,
                                            Device requested,
                                            std::uint32_t max_rounds)
{
    Outcome<LowirLiveness> out;
    if (body.temps.size() > kMaxTemps || body.parameter_count > body.temps.size()) {
        out.error = "unsupported LowIR temporary count or invalid parameter count";
        return out;
    }
    auto lowered = lower_cfg(body);
    if (!lowered) { out.error = lowered.error; return out; }
    const auto& cfg = lowered.value;
    const std::size_t n = cfg.block_ids.size();
    const std::size_t m = cfg.predecessors.size();
    // The reversed graph has n block nodes and m edge nodes, with 2m arcs.
    if (n + m >= UINT32_MAX || m > UINT32_MAX / 2) {
        out.error = "liveness graph exceeds 32-bit CSR capacity";
        return out;
    }
    std::vector<BlockFacts> blocks(n);
    std::vector<EdgeFacts> edges(m);
    if (!collect_facts(body, cfg, blocks, edges, out.error)) return out;

    FlowGraph graph;
    graph.generate.resize(n + m);
    graph.kill.resize(n + m);
    graph.predecessor_offsets.reserve(n + m + 1);
    graph.predecessors.reserve(2 * m);
    graph.predecessor_offsets.push_back(0);
    // A block receives the live sets of its outgoing edge nodes. The edge
    // nodes receive the live-in set of their destination block.
    std::vector<std::vector<Id>> outgoing(n);
    for (std::size_t b = 0; b < n; ++b)
        for (Id e = cfg.predecessor_offsets[b]; e < cfg.predecessor_offsets[b + 1]; ++e)
            outgoing[cfg.predecessors[e]].push_back(static_cast<Id>(n + e));
    for (const auto& list : outgoing) {
        graph.predecessors.insert(graph.predecessors.end(), list.begin(), list.end());
        graph.predecessor_offsets.push_back(static_cast<Id>(graph.predecessors.size()));
    }
    for (std::size_t b = 0; b < n; ++b) {
        for (Id e = cfg.predecessor_offsets[b]; e < cfg.predecessor_offsets[b + 1]; ++e) {
            graph.predecessors.push_back(static_cast<Id>(b));
            graph.predecessor_offsets.push_back(static_cast<Id>(graph.predecessors.size()));
        }
    }

    auto& result = out.value;
    result.block_ids = cfg.block_ids;
    result.live_in.resize(n);
    result.live_out.resize(n);
    const std::size_t word_slices = (body.temps.size() + 63) / 64;
    const std::size_t slices = word_slices ? word_slices : 1;
    for (std::size_t slice = 0; slice < slices; ++slice) {
        const std::size_t base = slice * 64;
        std::fill(graph.generate.begin(), graph.generate.end(), 0);
        std::fill(graph.kill.begin(), graph.kill.end(), 0);
        for (std::size_t b = 0; b < n; ++b) {
            for (Id id : blocks[b].uses) set_bit(graph.generate[b], id, base);
            for (Id id : blocks[b].defs) set_bit(graph.kill[b], id, base);
        }
        for (std::size_t e = 0; e < m; ++e)
            for (Id id : edges[e].phi_uses) set_bit(graph.generate[n + e], id, base);

        auto solved = solve_flow(graph, requested, max_rounds);
        out.used = solved.used;
        if (!solved) {
            out.error = solved.error;
            out.value = LowirLiveness{};
            return out;
        }
        if (solved.value.values.size() != n + m) {
            out.error = "flow solver returned an invalid liveness result size";
            out.value = LowirLiveness{};
            return out;
        }
        if (solved.value.rounds > result.rounds) result.rounds = solved.value.rounds;
        for (std::size_t b = 0; b < n; ++b) {
            const auto in = solved.value.values[b];
            std::uint64_t live_out = 0;
            for (Id node : outgoing[b]) live_out |= solved.value.values[node];
            for (std::size_t bit = 0; bit < 64 && base + bit < body.temps.size(); ++bit) {
                const auto mask = std::uint64_t{1} << bit;
                if (in & mask) result.live_in[b].push_back(static_cast<Id>(base + bit));
                if (live_out & mask) result.live_out[b].push_back(static_cast<Id>(base + bit));
            }
        }
    }
    return out;
}

} } // namespace cxc::gpu_compile
