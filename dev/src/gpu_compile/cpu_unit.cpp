#include "stages.hpp"

#include <cassert>
#include <string>
#include <vector>

int main() {
    using namespace cxc::gpu_compile;
    const std::string bytes(" \t\v\f\r\nAz_9'\"/!\x80", 14);
    auto classes = classify(bytes, Device::cpu);
    assert(classes && classes.used == Device::cpu && classes.value.size() == bytes.size());
    const ByteClass expected[] = {ByteClass::space, ByteClass::space, ByteClass::space,
        ByteClass::space, ByteClass::newline, ByteClass::newline, ByteClass::identifier,
        ByteClass::identifier, ByteClass::identifier, ByteClass::digit, ByteClass::quote,
        ByteClass::quote, ByteClass::slash, ByteClass::punctuation};
    for (std::size_t i = 0; i < 14; ++i) assert(classes.value[i] == expected[i]);
    assert(classify(std::string(1, static_cast<char>(0x80)), Device::cpu).value[0] == ByteClass::non_ascii);

    FlowGraph chain{{0, 0, 1, 2}, {0, 1}, {1, 0, 0}, {0, 0, 0}};
    auto flow = solve_flow(chain, Device::cpu, 4);
    assert(flow && flow.used == Device::cpu && flow.value.values == std::vector<std::uint64_t>({1, 1, 1}));
    // Same fixture as device-unit; the fourth sweep confirms convergence.
    const FlowGraph diamond{{0, 0, 1, 2, 4}, {0, 1, 1, 2}, {1, 2, 4, 0}, {0, 0, 0, 0}};
    auto diamond_flow = flow_cpu(diamond, 4);
    assert(diamond_flow && diamond_flow.value.rounds == 4);
    assert(diamond_flow.value.values == std::vector<std::uint64_t>({1, 3, 7, 7}));
    assert(!flow_cpu(diamond, 3));
    assert(!flow_cpu(diamond, 0));
    FlowGraph cycle{{0, 1, 2}, {1, 0}, {0, 0}, {0, 0}};
    flow = flow_cpu(cycle, 3);
    assert(flow && flow.value.values == std::vector<std::uint64_t>({0, 0}));
    cycle.generate[0] = 1;
    cycle.kill[1] = 1;
    flow = flow_cpu(cycle, 4);
    assert(flow && flow.value.values == std::vector<std::uint64_t>({1, 0}));
    assert(!flow_cpu(chain, 0));
    FlowGraph empty;
    flow = flow_cpu(empty, 0);
    assert(flow && flow.value.values.empty() && flow.value.rounds == 0);
    std::string error;
    FlowGraph bad{{0, 2}, {1}, {0}, {0}};
    assert(!valid_graph(bad, error) && !error.empty());
    bad = FlowGraph{{0, 1}, {1}, {0}, {0}};
    assert(!valid_graph(bad, error));
#ifndef CXC_GPU_CUDA
    assert(!classify("x", Device::gpu));
    assert(!solve_flow(empty, Device::gpu, 1));
#endif
    return 0;
}
