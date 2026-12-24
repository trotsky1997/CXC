#include "gpu_compile/lowir_stack_lifetime_cfg.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <set>
#include <tuple>
#include <vector>

namespace cxc { namespace gpu_compile {
namespace {

struct Point {
    lowir::InstId id;
    lowir::BlockId block;
    const lowir::Instruction* inst;
};

struct Allocation {
    lowir::InstId instruction;
    lowir::TempId temp;
};

struct Save {
    lowir::TempId temp;
    std::vector<std::uint32_t> allocations_at_save;
};

struct FlowNode {
    std::vector<std::uint32_t> predecessors;
    std::vector<std::uint32_t> successors;
    std::vector<std::uint32_t> generate;
    std::vector<std::uint32_t> use;
    std::size_t source_byte_offset = 0;
};

// Local LifetimeFlowGraph/solve_lifetime_flow form: may-invalid facts join by union. Nodes are
// individual instructions, so transfers and diagnostics retain LowIR source
// locations rather than collapsing observations to block boundaries.
struct LifetimeFlowGraph {
    std::vector<FlowNode> nodes;
};

struct LifetimeFlowResult {
    std::vector<std::vector<std::uint32_t>> in;
    std::vector<std::vector<std::uint32_t>> out;
    std::uint32_t rounds = 0;
    bool converged=false;
};

LifetimeFlowResult solve_lifetime_flow(const LifetimeFlowGraph& graph, std::uint32_t maximum_rounds) {
    LifetimeFlowResult result;
    result.in.resize(graph.nodes.size());
    result.out.resize(graph.nodes.size());
    bool changed = true;
    while (changed && result.rounds < maximum_rounds) {
        changed = false;
        ++result.rounds;
        for (std::uint32_t n = 0; n < graph.nodes.size(); ++n) {
            std::vector<std::uint32_t> incoming;
            for (std::uint32_t p : graph.nodes[n].predecessors) {
                incoming.insert(incoming.end(), result.out[p].begin(), result.out[p].end());
            }
            std::sort(incoming.begin(), incoming.end());
            incoming.erase(std::unique(incoming.begin(), incoming.end()), incoming.end());
            auto outgoing = incoming;
            outgoing.insert(outgoing.end(), graph.nodes[n].generate.begin(), graph.nodes[n].generate.end());
            std::sort(outgoing.begin(), outgoing.end());
            outgoing.erase(std::unique(outgoing.begin(), outgoing.end()), outgoing.end());
            if (incoming != result.in[n] || outgoing != result.out[n]) {
                result.in[n] = std::move(incoming);
                result.out[n] = std::move(outgoing);
                changed = true;
            }
        }
    }
    result.converged=!changed;
    return result;
}

bool pointer_temp(const lowir::FunctionBody& body, lowir::Value value) {
    return value.is(lowir::ValueKind::Temp) && value.index < body.temps.size() &&
        body.temps[value.index].type.is_pointer();
}

std::vector<std::uint32_t> fact_union(const std::vector<std::uint32_t>& a,
                                      const std::vector<std::uint32_t>& b) {
    std::vector<std::uint32_t> out = a;
    out.insert(out.end(), b.begin(), b.end());
    std::sort(out.begin(), out.end());
    out.erase(std::unique(out.begin(), out.end()), out.end());
    return out;
}

bool has_fact(const std::vector<std::uint32_t>& facts, std::uint32_t id) {
    return std::binary_search(facts.begin(), facts.end(), id);
}

} // namespace

Outcome<LowirStackLifetimeResult> analyze_lowir_stack_lifetimes(
    const lowir::FunctionBody& body, const LowirPointerOrigins& pointer_origins,
    Device requested, std::uint32_t maximum_rounds) {
    // The current transfer is a finite monotone may analysis. Keep the device
    // field explicit for parity with the shared flow-analysis interfaces.
    (void)requested;
    LowirStackLifetimeResult result;
    result.used = Device::cpu;

    const auto cfg_outcome = lower_cfg(body);
    if (!cfg_outcome) return {{},Device::cpu,cfg_outcome.error};
    const LowirCfg& cfg = cfg_outcome.value;

    std::vector<Point> points;
    std::vector<std::vector<std::uint32_t>> block_points(body.blocks.size());
    std::vector<bool> visited(body.instructions.size(), false);
    for (std::uint32_t dense = 0; dense < cfg.block_ids.size(); ++dense) {
        const lowir::BlockId block_id = cfg.block_ids[dense];
        if (block_id >= body.blocks.size()) continue;
        const auto& block = body.blocks[block_id];
        lowir::InstId id = block.first;
        while (id != lowir::kNoId && id < body.instructions.size() && !visited[id]) {
            visited[id] = true;
            const std::uint32_t point = static_cast<std::uint32_t>(points.size());
            points.push_back({id, block_id, &body.instructions[id]});
            block_points[block_id].push_back(point);
            if (id == block.last) break;
            id = body.instructions[id].next;
        }
        if (block.first != lowir::kNoId && (block_points[block_id].empty() ||
            points[block_points[block_id].back()].id != block.last)) {
            const lowir::InstId at = block.last < body.instructions.size() ? block.last : block.first;
            result.unsupported.push_back({at, block_id,
                at < body.instructions.size() ? body.location_of(body.instructions[at]) : lowir::DebugLocation{},
                StackLifetimeUnsupportedKind::malformed_block_chain});
        }
    }

    LifetimeFlowGraph graph;
    graph.nodes.resize(points.size());
    for (std::uint32_t b = 0; b < block_points.size(); ++b) {
        const auto& sequence = block_points[b];
        for (std::size_t i = 1; i < sequence.size(); ++i)
            graph.nodes[sequence[i]].predecessors.push_back(sequence[i - 1]);
    }
    for (std::uint32_t dense = 0; dense < cfg.block_ids.size(); ++dense) {
        const lowir::BlockId block_id = cfg.block_ids[dense];
        if (block_id >= body.blocks.size() || block_points[block_id].empty()) continue;
        const std::uint32_t first = block_points[block_id].front();
        for (std::uint32_t edge = cfg.predecessor_offsets[dense]; edge < cfg.predecessor_offsets[dense + 1]; ++edge) {
            const std::uint32_t pred_dense = cfg.predecessors[edge];
            if (pred_dense >= cfg.block_ids.size()) continue;
            const lowir::BlockId pred = cfg.block_ids[pred_dense];
            if (pred < block_points.size() && !block_points[pred].empty())
                graph.nodes[first].predecessors.push_back(block_points[pred].back());
        }
    }
    for (std::uint32_t n = 0; n < graph.nodes.size(); ++n) {
        auto& predecessors = graph.nodes[n].predecessors;
        std::sort(predecessors.begin(), predecessors.end());
        predecessors.erase(std::unique(predecessors.begin(), predecessors.end()), predecessors.end());
    }

    std::map<lowir::InstId, std::uint32_t> allocation_fact;
    std::vector<Allocation> allocations;
    for (const auto& point : points) {
        const auto& inst = *point.inst;
        if (inst.op == lowir::Opcode::StackAlloc && inst.result < body.temps.size() &&
            body.temps[inst.result].type.is_pointer()) {
            const auto fact = static_cast<std::uint32_t>(allocations.size());
            allocation_fact.emplace(point.id, fact);
            allocations.push_back({point.id, inst.result});
        }
    }

    // A save captures the allocation identities known to have executed on
    // each path. The capture set is conservative at joins; unknown restores
    // invalidate every tracked allocation and are reported explicitly.
    std::vector<std::vector<std::uint32_t>> save_capture(body.temps.size());
    std::vector<std::vector<std::uint32_t>> invalidated(points.size());
    std::vector<std::vector<Save>> save_stacks(body.blocks.size());
    std::vector<std::vector<std::uint32_t>> active(body.blocks.size());
    for (std::uint32_t n = 0; n < points.size(); ++n) {
        const auto& point = points[n];
        const auto& inst = *point.inst;
        auto& live = active[point.block];
        auto& saves = save_stacks[point.block];
        if (inst.op == lowir::Opcode::StackSave && inst.result < body.temps.size() &&
            body.temps[inst.result].type.is_pointer()) {
            save_capture[inst.result] = live;
            saves.push_back({inst.result, live});
        } else if (inst.op == lowir::Opcode::StackAlloc) {
            auto fact = allocation_fact.find(point.id);
            if (fact != allocation_fact.end()) live.push_back(fact->second);
        } else if (inst.op == lowir::Opcode::StackRestore) {
            if (!pointer_temp(body, inst.ops[0])) {
                for (std::uint32_t f = 0; f < allocations.size(); ++f) invalidated[n].push_back(f);
                result.unsupported.push_back({point.id, point.block, body.location_of(inst),
                    StackLifetimeUnsupportedKind::untracked_restore});
                live.clear(); saves.clear();
            } else {
                auto save = std::find_if(saves.begin(), saves.end(), [&](const Save& s) { return s.temp == inst.ops[0].index; });
                if (save == saves.end()) {
                    for (std::uint32_t f = 0; f < allocations.size(); ++f) invalidated[n].push_back(f);
                    result.unsupported.push_back({point.id, point.block, body.location_of(inst),
                        StackLifetimeUnsupportedKind::untracked_restore});
                    live.clear(); saves.clear();
                } else {
                    for (std::uint32_t f : live)
                        if (!std::binary_search(save->allocations_at_save.begin(), save->allocations_at_save.end(), f))
                            invalidated[n].push_back(f);
                    live = save->allocations_at_save;
                    saves.erase(save + 1, saves.end());
                }
            }
        }
        graph.nodes[n].generate = invalidated[n];
    }

    const LifetimeFlowResult flow = solve_lifetime_flow(graph, maximum_rounds);
    if(!flow.converged)return {{},Device::cpu,"stack lifetime flow reached its round limit"};
    result.rounds = flow.rounds;
    for (std::uint32_t n = 0; n < points.size(); ++n) {
        const auto& point = points[n];
        const auto& inst = *point.inst;
        if (inst.op != lowir::Opcode::Load && inst.op != lowir::Opcode::Store) continue;
        const bool load = inst.op == lowir::Opcode::Load;
        const lowir::Value address = inst.ops[load ? 0 : 1];
        if (!pointer_temp(body, address)) continue;
        auto found = std::find_if(allocations.begin(), allocations.end(), [&](const Allocation& a) {
            return a.temp == address.index;
        });
        if (found == allocations.end()) {
            const auto origin = std::find_if(pointer_origins.rows.begin(), pointer_origins.rows.end(),
                [&](const LowirPointerOriginRow& row) { return row.temp == address.index; });
            if (origin != pointer_origins.rows.end() && (origin->unknown || !origin->origins.empty()))
                result.unsupported.push_back({point.id, point.block, body.location_of(inst),
                    StackLifetimeUnsupportedKind::unknown_or_derived_address});
            continue;
        }
        const std::uint32_t fact = static_cast<std::uint32_t>(found - allocations.begin());
        if (!has_fact(flow.in[n], fact)) continue;
        lowir::InstId restore = lowir::kNoId;
        std::vector<std::uint32_t> frontier=graph.nodes[n].predecessors;
        std::vector<bool> visited_restore(points.size(),false);
        for(std::size_t i=0;i<frontier.size() && restore==lowir::kNoId;++i) {
            const auto p=frontier[i];
            if(p>=points.size() || visited_restore[p] || !has_fact(flow.out[p],fact))continue;
            visited_restore[p]=true;
            if(has_fact(invalidated[p],fact))restore=points[p].id;
            else frontier.insert(frontier.end(),graph.nodes[p].predecessors.begin(),
                graph.nodes[p].predecessors.end());
        }
        if (restore == lowir::kNoId) continue;
        result.observations.push_back({point.id, address.index, found->instruction, restore,
            point.block, body.location_of(inst), load ? StackLifetimeAccessKind::load : StackLifetimeAccessKind::store});
    }
    std::sort(result.observations.begin(), result.observations.end(), [](const auto& a, const auto& b) {
        return std::tie(a.instruction, a.address_temp, a.allocation, a.restore) <
               std::tie(b.instruction, b.address_temp, b.allocation, b.restore);
    });
    std::sort(result.unsupported.begin(), result.unsupported.end(), [](const auto& a, const auto& b) {
        return std::tie(a.instruction, a.kind) < std::tie(b.instruction, b.kind);
    });
    return {std::move(result),Device::cpu,{}};
}

}} // namespace cxc::gpu_compile
