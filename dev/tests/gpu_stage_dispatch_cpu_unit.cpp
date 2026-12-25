// SPDX-License-Identifier: Apache-2.0
#include "gpu_compile/stages.hpp"
#include <cassert>
#include <cstdint>
#include <vector>

using namespace cxc::gpu_compile;

int main() {
    assert(!gpu_backend_built());
    const auto invalid = static_cast<Device>(99);
    const std::string source = "A 1\n/";
    const std::vector<ByteClass> expected{
        ByteClass::identifier, ByteClass::space, ByteClass::digit,
        ByteClass::newline, ByteClass::slash};
    FlowGraph graph;
    graph.predecessor_offsets = {0, 0, 1};
    graph.predecessors = {0};
    graph.generate = {1, 2};
    graph.kill = {0, 0};
    for (auto requested : {Device::cpu, Device::automatic}) {
        auto classes = classify(source, requested);
        assert(classes && classes.used == Device::cpu && classes.value == expected);
        auto flow = solve_flow(graph, requested, 8);
        assert(flow && flow.used == Device::cpu);
        assert((flow.value.values == std::vector<std::uint64_t>{1, 3}));
    }
    auto no_classes = classify(source, Device::gpu);
    assert(!no_classes && no_classes.used == Device::gpu && no_classes.value.empty());
    auto no_flow = solve_flow(graph, Device::gpu, 8);
    assert(!no_flow && no_flow.used == Device::gpu && no_flow.value.values.empty());
    assert(no_flow.value.rounds == 0);
    auto invalid_classes = classify(source, invalid);
    assert(!invalid_classes && invalid_classes.error == "invalid execution device");
    assert(invalid_classes.value.empty());
    auto invalid_flow = solve_flow(graph, invalid, 8);
    assert(!invalid_flow && invalid_flow.error == "invalid execution device");
    assert(invalid_flow.value.values.empty() && invalid_flow.value.rounds == 0);
}
