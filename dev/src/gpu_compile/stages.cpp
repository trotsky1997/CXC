#include "stages.hpp"

#include <limits>

namespace cxc { namespace gpu_compile {

bool gpu_backend_built() noexcept {
#ifdef CXC_GPU_CUDA
    return true;
#else
    return false;
#endif
}

bool valid_graph(const FlowGraph& graph, std::string& error) {
    const auto n = graph.generate.size();
    const auto m = graph.predecessors.size();
    if (!n && !m && graph.kill.empty() && graph.predecessor_offsets.empty()) {
        error.clear();
        return true;
    }
    if (n > std::numeric_limits<std::uint32_t>::max() ||
        graph.kill.size() != n || graph.predecessor_offsets.size() != n + 1) {
        error = "invalid graph dimensions";
        return false;
    }
    if (graph.predecessor_offsets.empty() || graph.predecessor_offsets.front() != 0 ||
        graph.predecessor_offsets.back() != m) {
        error = "invalid CSR bounds";
        return false;
    }
    for (std::size_t i = 1; i < graph.predecessor_offsets.size(); ++i) {
        if (graph.predecessor_offsets[i] < graph.predecessor_offsets[i - 1] ||
            graph.predecessor_offsets[i] > m) {
            error = "invalid CSR offsets";
            return false;
        }
    }
    for (auto predecessor : graph.predecessors) {
        if (predecessor >= n) {
            error = "predecessor index out of range";
            return false;
        }
    }
    error.clear();
    return true;
}

Outcome<std::vector<ByteClass>> classify(const std::string& source, Device requested) {
    if (requested == Device::cpu) return classify_cpu(source);
    if (requested != Device::gpu && requested != Device::automatic) {
        Outcome<std::vector<ByteClass>> result;
        result.error = "invalid execution device";
        return result;
    }
#ifdef CXC_GPU_CUDA
    auto accelerated = classify_gpu(source);
    if (requested == Device::gpu || accelerated) return accelerated;
#else
    if (requested == Device::gpu) {
        Outcome<std::vector<ByteClass>> result;
        result.used = Device::gpu;
        result.error = "GPU backend unavailable";
        return result;
    }
#endif
    auto result = classify_cpu(source);
    result.used = Device::cpu;
    return result;
}

Outcome<FlowResult> solve_flow(const FlowGraph& graph, Device requested,
                               std::uint32_t maximum_rounds) {
    if (requested == Device::cpu) return flow_cpu(graph, maximum_rounds);
    if (requested != Device::gpu && requested != Device::automatic) {
        Outcome<FlowResult> result;
        result.error = "invalid execution device";
        return result;
    }
#ifdef CXC_GPU_CUDA
    auto accelerated = flow_gpu(graph, maximum_rounds);
    if (requested == Device::gpu || accelerated) return accelerated;
#else
    if (requested == Device::gpu) {
        Outcome<FlowResult> result;
        result.used = Device::gpu;
        result.error = "GPU backend unavailable";
        return result;
    }
#endif
    auto result = flow_cpu(graph, maximum_rounds);
    result.used = Device::cpu;
    return result;
}

} } // namespace cxc::gpu_compile
