#include "gpu_compile/native_strict_exception_flow.hpp"

#include <cassert>

using namespace cxc::gpu_compile;

namespace {

// Explicit exceptional CFG material with non-dense block IDs. Block 4 has
// ordinary and exceptional successors. The handler reaches a loop in block 9.
struct Fixture {
    LowirCfg cfg;
    LowirEhRegions regions;
    std::vector<NativeExceptionEdge> edges;
    std::vector<NativeInstructionPlacement> placements;
    LowirInitFacts init;
    LowirStackLifetimeResult stack;

    Fixture()
    {
        cfg.block_ids = {4, 6, 8, 9};
        cfg.block_to_dense.assign(10, LowirCfg::kNoDenseBlock);
        for (std::uint32_t i = 0; i < cfg.block_ids.size(); ++i)
            cfg.block_to_dense[cfg.block_ids[i]] = i;
        cfg.entry = 0;
        cfg.predecessor_offsets = {0, 0, 1, 2, 4};
        cfg.predecessors = {0, 0, 2, 3};
        LowirEhRegionMarker marker;
        marker.kind = LowirEhRegionMarkerKind::Cleanup;
        marker.instruction = 30;
        marker.block = 8;
        marker.source_id = 7;
        regions.markers.push_back(marker);
        edges.push_back({12, 4, 8, 30});
        placements = {{12, 4}, {30, 8}, {31, 8}, {40, 9}, {20, 6}};
        init.node_to_inst = {lowir::kNoId, 20, 31};
        init.node_locations.resize(3);
        LowirStackLifetimeObservation obs;
        obs.instruction = 40;
        obs.block = 9;
        obs.allocation = 5;
        obs.restore = 11;
        stack.observations.push_back(obs);
    }

    NativeExceptionFlowInput input() const
    {
        return {&regions, &cfg, &edges, &placements, &init, &stack};
    }
};

bool has_issue(const NativeExceptionFlowSummary& summary, NativeExceptionFlowIssueKind kind)
{
    for (const auto& issue : summary.issues)
        if (issue.kind == kind) return true;
    return false;
}

void explicit_exception_edge()
{
    Fixture fixture;
    const auto summary = summarize_native_exception_flow(fixture.input());
    assert(summary.issues.empty());
    assert(summary.paths.size() == 1);
    const auto& path = summary.paths.front();
    assert(path.edge.origin == 12 && path.handler.source_id == 7);
    assert((path.reachable_blocks == std::vector<lowir::BlockId>{8, 9}));
    assert(path.init_sites.size() == 1 && path.init_sites[0].instruction == 31);
    assert(path.stack_observations.size() == 1);
    assert(path.stack_observations[0].allocation == 5);
    assert(path.stack_observations[0].restore == 11);
}

void missing_material()
{
    const auto empty = summarize_native_exception_flow({});
    assert(empty.paths.empty());
    assert(has_issue(empty, NativeExceptionFlowIssueKind::missing_cfg));
    assert(has_issue(empty, NativeExceptionFlowIssueKind::missing_regions));
    assert(has_issue(empty, NativeExceptionFlowIssueKind::missing_edges));
    assert(has_issue(empty, NativeExceptionFlowIssueKind::missing_placements));
    assert(has_issue(empty, NativeExceptionFlowIssueKind::missing_init));
    assert(has_issue(empty, NativeExceptionFlowIssueKind::missing_stack));

    Fixture fixture;
    auto input = fixture.input();
    input.init = nullptr;
    input.stack = nullptr;
    auto summary = summarize_native_exception_flow(input);
    assert(summary.paths.size() == 1);
    assert(summary.paths[0].init_sites.empty());
    assert(has_issue(summary, NativeExceptionFlowIssueKind::missing_init));
    assert(has_issue(summary, NativeExceptionFlowIssueKind::missing_stack));

    fixture.edges.clear();
    summary = summarize_native_exception_flow(fixture.input());
    assert(summary.paths.empty()); // CFG successors do not establish EH edges.
}

void reject_unbound_evidence()
{
    Fixture fixture;
    fixture.edges[0].to = 6;
    auto summary = summarize_native_exception_flow(fixture.input());
    assert(summary.paths.empty());
    assert(has_issue(summary, NativeExceptionFlowIssueKind::missing_handler));
    fixture.edges[0].to = 9;
    summary = summarize_native_exception_flow(fixture.input());
    assert(summary.paths.empty());
    assert(has_issue(summary, NativeExceptionFlowIssueKind::invalid_edge));
    fixture.cfg.predecessors[0] = 99;
    summary = summarize_native_exception_flow(fixture.input());
    assert(summary.paths.empty());
    assert(has_issue(summary, NativeExceptionFlowIssueKind::malformed_cfg));
}

} // namespace

int main()
{
    explicit_exception_edge();
    missing_material();
    reject_unbound_evidence();
}
