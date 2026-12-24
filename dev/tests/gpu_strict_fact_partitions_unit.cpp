#include "../src/gpu_compile/strict_fact_partitions.hpp"

#include <cassert>
#include <cstdint>
#include <vector>

namespace cxc { namespace gpu_compile { namespace {

StrictFactPartitionNode node(std::vector<std::uint32_t> predecessors,
                             std::vector<std::uint32_t> generate,
                             std::vector<std::uint32_t> kill,
                             std::vector<std::uint32_t> use,
                             std::size_t offset) {
    StrictFactPartitionNode n;
    n.predecessors = std::move(predecessors);
    n.generate = std::move(generate);
    n.kill = std::move(kill);
    n.use = std::move(use);
    n.source_byte_offset = offset;
    return n;
}

void more_than_64_facts_and_deterministic_order() {
    std::vector<StrictFactPartitionNode> cfg;
    std::vector<std::uint32_t> all;
    for (std::uint32_t id = 0; id < 130; ++id) {
        all.push_back(id);
        cfg.push_back(node({}, {id}, {}, {}, id));
    }
    cfg.push_back(node({0, 63, 64, 127, 128, 129}, {}, {},
                       {129, 64, 0, 127, 63}, 1000));

    const auto r = analyze_strict_fact_partitions(cfg, Device::cpu, 64);
    assert(r);
    assert(r.used == Device::cpu);
    assert(r.value.in_facts.back().size() == 6);
    assert((r.value.in_facts.back() ==
            std::vector<std::uint32_t>{0, 63, 64, 127, 128, 129}));
    assert(r.value.diagnostics.size() == 5);
    assert(r.value.diagnostics[0].fact_id == 0);
    assert(r.value.diagnostics[1].fact_id == 63);
    assert(r.value.diagnostics[2].fact_id == 64);
    assert(r.value.diagnostics[3].fact_id == 127);
    assert(r.value.diagnostics[4].fact_id == 129);
    for (const auto& d : r.value.diagnostics) {
        assert(d.node_index == 130);
        assert(d.source_byte_offset == 1000);
        assert(d.invalid_after_transfer);
    }
}

void loop_and_kill_transfer_across_partition() {
    const std::uint32_t fact = 130;
    std::vector<StrictFactPartitionNode> cfg{
        node({}, {fact}, {}, {}, 1),
        node({0, 2}, {}, {}, {fact}, 2),
        node({1}, {}, {fact}, {fact}, 3)};
    const auto r = analyze_strict_fact_partitions(cfg, Device::cpu, 32);
    assert(r);
    assert((r.value.in_facts[1] == std::vector<std::uint32_t>{fact}));
    assert((r.value.in_facts[2] == std::vector<std::uint32_t>{fact}));
    assert(r.value.out_facts[2].empty());
    assert(r.value.diagnostics.size() == 2);
    assert(r.value.diagnostics[0].node_index == 1);
    assert(r.value.diagnostics[0].invalid_after_transfer);
    assert(r.value.diagnostics[1].node_index == 2);
    assert(!r.value.diagnostics[1].invalid_after_transfer);
}

void invalid_lists_and_budget_preserve_failure() {
    const auto overlap = analyze_strict_fact_partitions(
        std::vector<StrictFactPartitionNode>{node({}, {70}, {70}, {}, 0)},
        Device::cpu, 8);
    assert(!overlap);

    const auto budget = analyze_strict_fact_partitions(
        std::vector<StrictFactPartitionNode>{
            node({}, {70}, {}, {}, 0), node({0}, {}, {}, {70}, 1)},
        Device::cpu, 0);
    assert(!budget);
    assert(!budget.error.empty());
}

} // namespace

// Standalone source-only unit entry point. Integration: compile this file with
// strict_fact_partitions.cpp, strict_facts.cpp, and the existing stages.cpp
// stage/backend implementation; no manifest or generated registration is
// required by this source.
int main() {
    more_than_64_facts_and_deterministic_order();
    loop_and_kill_transfer_across_partition();
    invalid_lists_and_budget_preserve_failure();
    return 0;
}

} } } // namespace cxc::gpu_compile
