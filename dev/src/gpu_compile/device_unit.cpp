#include "stages.hpp"

#include <cstdint>
#include <iostream>
#include <string>
#include <vector>

namespace {

using cxc::gpu_compile::ByteClass;
using cxc::gpu_compile::Device;
using cxc::gpu_compile::FlowGraph;
using cxc::gpu_compile::FlowResult;

bool expect(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        return false;
    }
    return true;
}

bool unavailable(const std::string& error) {
    // Backend implementations use this explicit message when no usable CUDA
    // device is present. Only this condition is a test skip.
    return error == "CUDA device unavailable";
}

int run_tests() {
    using namespace cxc::gpu_compile;

    if (!gpu_backend_built()) {
        std::cerr << "SKIP: CUDA backend was not built\n";
        return 77;
    }

    bool ok = true;
    const std::string source = "A z9\n\"q\" /+\xC3\xA9";
    const std::vector<ByteClass> expected{
        ByteClass::identifier, ByteClass::space,
        ByteClass::identifier, ByteClass::digit, ByteClass::newline,
        ByteClass::quote, ByteClass::identifier, ByteClass::quote,
        ByteClass::space, ByteClass::slash, ByteClass::punctuation,
        ByteClass::non_ascii, ByteClass::non_ascii
    };

    const auto classified = classify_gpu(source);
    if (!classified) {
        if (unavailable(classified.error)) {
            std::cerr << "SKIP: " << classified.error << '\n';
            return 77;
        }
        std::cerr << "FAIL: classify_gpu: " << classified.error << '\n';
        return 1;
    }
    ok &= expect(classified.used == Device::gpu, "classification did not report GPU device");
    ok &= expect(classified.value == expected, "classification classes differ from fixture");

    const auto empty_classification = classify_gpu("");
    if (!empty_classification) {
        if (unavailable(empty_classification.error)) {
            std::cerr << "SKIP: " << empty_classification.error << '\n';
            return 77;
        }
        std::cerr << "FAIL: empty classify_gpu: " << empty_classification.error << '\n';
        return 1;
    }
    ok &= expect(empty_classification.used == Device::gpu, "empty classification did not report GPU device");
    ok &= expect(empty_classification.value.empty(), "empty classification produced values");

    // Incoming predecessors: 0 has none; 1 <- 0; 2 <- 1; 3 <- 1,2.
    // Each synchronous round computes generate[node] union predecessor values
    // minus kill[node]. The fixed point is {1, 3, 7, 7} after three changing sweeps;
    // a fourth, unchanged sweep confirms convergence.
    FlowGraph graph;
    graph.predecessor_offsets = {0, 0, 1, 2, 4};
    graph.predecessors = {0, 1, 1, 2};
    graph.generate = {1, 2, 4, 0};
    graph.kill = {0, 0, 0, 0};

    const auto flowed = flow_gpu(graph, 4);
    if (!flowed) {
        if (unavailable(flowed.error)) {
            std::cerr << "SKIP: " << flowed.error << '\n';
            return 77;
        }
        std::cerr << "FAIL: flow_gpu: " << flowed.error << '\n';
        return 1;
    }
    ok &= expect(flowed.used == Device::gpu, "flow did not report GPU device");
    ok &= expect(flowed.value.values == std::vector<std::uint64_t>{1, 3, 7, 7},
                 "flow values differ from fixture");
    ok &= expect(flowed.value.rounds == 4, "flow round count differs from fixture");

    FlowGraph empty_graph;
    const auto empty_flow = flow_gpu(empty_graph, 0);
    if (!empty_flow) {
        if (unavailable(empty_flow.error)) {
            std::cerr << "SKIP: " << empty_flow.error << '\n';
            return 77;
        }
        std::cerr << "FAIL: empty flow_gpu: " << empty_flow.error << '\n';
        return 1;
    }
    ok &= expect(empty_flow.used == Device::gpu, "empty flow did not report GPU device");
    ok &= expect(empty_flow.value.values.empty(), "empty flow produced values");
    ok &= expect(empty_flow.value.rounds == 0, "empty flow used rounds");

    FlowGraph invalid = graph;
    invalid.predecessors[0] = 4;
    const auto invalid_result = flow_gpu(invalid, 8);
    ok &= expect(!invalid_result, "invalid graph was accepted");
    ok &= expect(invalid_result.used == Device::gpu, "invalid graph did not report GPU device");
    ok &= expect(!invalid_result.error.empty(), "invalid graph error was empty");

    const auto zero_budget = flow_gpu(graph, 0);
    ok &= expect(!zero_budget && zero_budget.used == Device::gpu,
                 "nonempty graph accepted zero round budget");

    const auto limited = flow_gpu(graph, 3);
    ok &= expect(!limited, "insufficient maximum rounds was accepted");
    ok &= expect(limited.used == Device::gpu, "round-limit error did not report GPU device");
    ok &= expect(!limited.error.empty(), "round-limit error was empty");

    return ok ? 0 : 1;
}

} // namespace

int main() {
    return run_tests();
}
