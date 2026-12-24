#include "strict_facts.hpp"

#include <cassert>
#include <cstdint>
#include <vector>

namespace cxc { namespace gpu_compile { namespace {

StrictNode node(std::vector<std::uint32_t> predecessors,
                std::uint64_t generate,
                std::uint64_t kill,
                std::uint64_t use,
                std::size_t offset) {
    StrictNode n;
    n.predecessors = std::move(predecessors);
    n.generate = generate;
    n.kill = kill;
    n.use_mask = use;
    n.source_byte_offset = offset;
    return n;
}

void branch_diamond_and_fact_ids() {
    const std::uint64_t fact = std::uint64_t{1} << 7;
    std::vector<StrictNode> cfg{
        node({}, fact, 0, 0, 10),
        node({0}, 0, 0, 0, 20),
        node({0}, 0, 0, 0, 30),
        node({1, 2}, 0, 0, fact, 40)};
    auto r = analyze_strict_facts(cfg, Device::cpu, 32);
    assert(r);
    assert(r.used == Device::cpu);
    assert(r.value.in_facts[3] == fact);
    assert(r.value.diagnostics.size() == 1);
    assert(r.value.diagnostics[0].fact_id == 7);
    assert(r.value.diagnostics[0].node_index == 3);
    assert(r.value.diagnostics[0].source_byte_offset == 40);
    assert(r.value.diagnostics[0].invalid_after_transfer);
}

void loop_and_kill_transfer() {
    const std::uint64_t fact = std::uint64_t{1} << 2;
    std::vector<StrictNode> cfg{
        node({}, fact, 0, 0, 1),
        node({0, 2}, 0, 0, fact, 2),
        node({1}, 0, fact, fact, 3)};
    auto r = analyze_strict_facts(cfg, Device::cpu, 32);
    assert(r);
    assert(r.value.in_facts[1] == fact);
    assert(r.value.in_facts[2] == fact);
    assert(r.value.out_facts[2] == 0);
    assert(r.value.diagnostics.size() == 2);
    assert(r.value.diagnostics[0].invalid_after_transfer);
    assert(!r.value.diagnostics[1].invalid_after_transfer);
}

void invalid_input_and_budget() {
    std::vector<StrictNode> bad{node({1}, 0, 0, 0, 0)};
    auto invalid = analyze_strict_facts(bad, Device::cpu, 8);
    assert(!invalid);

    std::vector<StrictNode> cfg{node({}, 1, 0, 0, 0), node({0}, 0, 0, 1, 1)};
    auto budget = analyze_strict_facts(cfg, Device::cpu, 0);
    assert(!budget);
}

} // namespace

// Standalone unit entry point; compile with the stage implementation and this
// file when a CPU-only test executable is desired.
int main() {
    branch_diamond_and_fact_ids();
    loop_and_kill_transfer();
    invalid_input_and_budget();
    return 0;
}

} } } // namespace cxc::gpu_compile
