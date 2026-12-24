#include "gpu_compile/native_strict_exception_flow.hpp"

#include <algorithm>
#include <unordered_map>
#include <unordered_set>

namespace cxc { namespace gpu_compile {
namespace {

bool is_handler(LowirEhRegionMarkerKind kind)
{
    return kind == LowirEhRegionMarkerKind::Cleanup ||
           kind == LowirEhRegionMarkerKind::Catch ||
           kind == LowirEhRegionMarkerKind::Filter ||
           kind == LowirEhRegionMarkerKind::CatchAll;
}

bool valid_cfg(const LowirCfg& cfg)
{
    const auto count = cfg.block_ids.size();
    if (cfg.predecessor_offsets.size() != count + 1 ||
        cfg.predecessor_offsets.front() != 0 ||
        cfg.predecessor_offsets.back() != cfg.predecessors.size())
        return false;
    if (count == 0)
        return cfg.entry == LowirCfg::kNoDenseBlock;
    if (cfg.entry >= count)
        return false;
    for (std::size_t i = 0; i < count; ++i) {
        const auto id = cfg.block_ids[i];
        if (id == lowir::kNoId || id >= cfg.block_to_dense.size() ||
            cfg.block_to_dense[id] != i ||
            cfg.predecessor_offsets[i] > cfg.predecessor_offsets[i + 1] ||
            cfg.predecessor_offsets[i + 1] > cfg.predecessors.size())
            return false;
    }
    for (auto pred : cfg.predecessors)
        if (pred >= count)
            return false;
    return true;
}

std::uint32_t dense_block(const LowirCfg& cfg, lowir::BlockId block)
{
    if (block >= cfg.block_to_dense.size())
        return LowirCfg::kNoDenseBlock;
    const auto dense = cfg.block_to_dense[block];
    if (dense >= cfg.block_ids.size() || cfg.block_ids[dense] != block)
        return LowirCfg::kNoDenseBlock;
    return dense;
}

} // namespace

NativeExceptionFlowSummary summarize_native_exception_flow(
    const NativeExceptionFlowInput& input)
{
    NativeExceptionFlowSummary result;
    using Issue = NativeExceptionFlowIssueKind;
    auto issue = [&](Issue kind, lowir::InstId inst = lowir::kNoId,
                     lowir::BlockId block = lowir::kNoId) {
        result.issues.push_back({kind, inst, block});
    };

    if (!input.regions) issue(Issue::missing_regions);
    if (!input.cfg) issue(Issue::missing_cfg);
    if (!input.edges) issue(Issue::missing_edges);
    if (!input.placements) issue(Issue::missing_placements);
    if (!input.init) issue(Issue::missing_init);
    else if (!input.init->supported()) issue(Issue::unsupported_init, input.init->unsupported_inst);
    if (!input.stack) issue(Issue::missing_stack);
    if (!input.regions || !input.cfg || !input.edges || !input.placements)
        return result;

    const auto& cfg = *input.cfg;
    if (!valid_cfg(cfg)) {
        issue(Issue::malformed_cfg);
        return result;
    }

    std::unordered_map<lowir::InstId, lowir::BlockId> placement;
    std::unordered_set<lowir::InstId> conflicts;
    for (const auto& p : *input.placements) {
        if (p.instruction == lowir::kNoId ||
            dense_block(cfg, p.block) == LowirCfg::kNoDenseBlock) {
            issue(Issue::conflicting_placement, p.instruction, p.block);
            continue;
        }
        const auto inserted = placement.emplace(p.instruction, p.block);
        if (!inserted.second && inserted.first->second != p.block) {
            conflicts.insert(p.instruction);
            issue(Issue::conflicting_placement, p.instruction, p.block);
        }
    }
    auto placed_in = [&](lowir::InstId inst, lowir::BlockId block) {
        const auto it = placement.find(inst);
        return inst != lowir::kNoId && conflicts.count(inst) == 0 &&
               it != placement.end() && it->second == block;
    };

    std::vector<std::vector<std::uint32_t>> successors(cfg.block_ids.size());
    for (std::uint32_t dst = 0; dst < cfg.block_ids.size(); ++dst)
        for (auto i = cfg.predecessor_offsets[dst]; i < cfg.predecessor_offsets[dst + 1]; ++i)
            successors[cfg.predecessors[i]].push_back(dst);

    if (input.init && input.init->supported()) {
        const auto& init = *input.init;
        for (std::size_t n = 1; n < init.node_to_inst.size(); ++n) {
            const auto inst = init.node_to_inst[n];
            if (inst == lowir::kNoId || !placement.count(inst) || conflicts.count(inst) ||
                n >= init.node_locations.size())
                issue(Issue::unmapped_init, inst);
        }
    }

    for (const auto& edge : *input.edges) {
        const auto from = dense_block(cfg, edge.from);
        const auto to = dense_block(cfg, edge.to);
        if (from == LowirCfg::kNoDenseBlock || to == LowirCfg::kNoDenseBlock ||
            !placed_in(edge.origin, edge.from) ||
            std::find(successors[from].begin(), successors[from].end(), to) == successors[from].end()) {
            issue(Issue::invalid_edge, edge.origin, edge.from);
            continue;
        }
        const LowirEhRegionMarker* handler = nullptr;
        for (const auto& marker : input.regions->markers) {
            if (marker.instruction == edge.handler_marker && marker.block == edge.to &&
                is_handler(marker.kind) && placed_in(marker.instruction, marker.block)) {
                handler = &marker;
                break;
            }
        }
        if (!handler) {
            issue(Issue::missing_handler, edge.handler_marker, edge.to);
            continue;
        }

        NativeExceptionPath path;
        path.edge = edge;
        path.handler = *handler;
        std::vector<bool> seen(cfg.block_ids.size(), false);
        std::vector<std::uint32_t> work{to};
        seen[to] = true;
        for (std::size_t pos = 0; pos < work.size(); ++pos) {
            for (auto next : successors[work[pos]]) {
                if (!seen[next]) {
                    seen[next] = true;
                    work.push_back(next);
                }
            }
        }
        for (std::uint32_t i = 0; i < seen.size(); ++i)
            if (seen[i]) path.reachable_blocks.push_back(cfg.block_ids[i]);
        auto reachable = [&](lowir::BlockId block) {
            const auto dense = dense_block(cfg, block);
            return dense != LowirCfg::kNoDenseBlock && seen[dense];
        };
        if (input.init && input.init->supported()) {
            const auto& init = *input.init;
            for (std::size_t n = 1; n < init.node_to_inst.size(); ++n) {
                const auto inst = init.node_to_inst[n];
                const auto it = placement.find(inst);
                if (inst != lowir::kNoId && it != placement.end() && !conflicts.count(inst) &&
                    n < init.node_locations.size() && reachable(it->second))
                    path.init_sites.push_back({static_cast<std::uint32_t>(n), inst,
                                               it->second, init.node_locations[n]});
            }
        }
        if (input.stack) {
            for (const auto& observation : input.stack->observations)
                if (placed_in(observation.instruction, observation.block) && reachable(observation.block))
                    path.stack_observations.push_back(observation);
            for (const auto& unsupported : input.stack->unsupported)
                if (reachable(unsupported.block)) path.stack_unsupported.push_back(unsupported);
        }
        result.paths.push_back(std::move(path));
    }
    if (input.stack && !input.stack->unsupported.empty()) issue(Issue::unsupported_stack);
    return result;
}

NativeExceptionFlowSummary collect_native_exception_flow(
    const lowir::FunctionBody& body, const LowirEhRegions& regions,
    const LowirCfg* ordinary, const LowirInitFacts* init,
    const LowirStackLifetimeResult* stack)
{
    if (regions.markers.empty()) return {};
    if (!ordinary || !valid_cfg(*ordinary)) {
        NativeExceptionFlowSummary result;
        result.issues.push_back({ordinary ? NativeExceptionFlowIssueKind::malformed_cfg
            : NativeExceptionFlowIssueKind::missing_cfg});
        return result;
    }

    std::vector<NativeInstructionPlacement> placements;
    for (auto id : ordinary->block_ids) {
        if (id >= body.blocks.size()) continue;
        const auto& block = body.blocks[id];
        auto inst = block.first;
        for (auto remaining = body.instructions.size(); remaining && inst < body.instructions.size(); --remaining) {
            placements.push_back({inst, id});
            if (inst == block.last) break;
            inst = body.instructions[inst].next;
        }
    }

    LowirCfg projection = *ordinary;
    std::vector<std::vector<std::uint32_t>> incoming(projection.block_ids.size());
    for (std::size_t dst = 0; dst < incoming.size(); ++dst)
        incoming[dst].assign(ordinary->predecessors.begin() + ordinary->predecessor_offsets[dst],
            ordinary->predecessors.begin() + ordinary->predecessor_offsets[dst + 1]);

    std::vector<NativeExceptionEdge> edges;
    for (const auto& marker : regions.markers) {
        if (marker.instruction >= body.instructions.size()) continue;
        const auto& inst = body.instructions[marker.instruction];
        if (inst.op != lowir::Opcode::EhTry && inst.op != lowir::Opcode::EhCleanup) continue;
        if (!inst.ops[0].is(lowir::ValueKind::Block)) continue;
        const auto target = inst.ops[0].index;
        auto handler = std::find_if(regions.markers.begin(), regions.markers.end(),
            [&](const auto& candidate) { return candidate.block == target && is_handler(candidate.kind); });
        auto handler_id = handler == regions.markers.end() ? lowir::kNoId : handler->instruction;
        edges.push_back({marker.instruction, marker.block, target, handler_id});
        const auto from = dense_block(projection, marker.block);
        const auto to = dense_block(projection, target);
        if (from == LowirCfg::kNoDenseBlock || to == LowirCfg::kNoDenseBlock) continue;
        auto& predecessors = incoming[to];
        if (std::find(predecessors.begin(), predecessors.end(), from) == predecessors.end())
            predecessors.push_back(from);
    }
    projection.predecessors.clear();
    projection.predecessor_offsets.assign(1, 0);
    for (const auto& predecessors : incoming) {
        projection.predecessors.insert(projection.predecessors.end(), predecessors.begin(), predecessors.end());
        projection.predecessor_offsets.push_back(static_cast<std::uint32_t>(projection.predecessors.size()));
    }
    auto result = summarize_native_exception_flow({&regions, &projection, &edges, &placements, init, stack});
    if (edges.empty()) result.issues.push_back({NativeExceptionFlowIssueKind::missing_edges});
    return result;
}

}} // namespace cxc::gpu_compile
