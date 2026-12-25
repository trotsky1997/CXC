#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace cxc { namespace gpu_compile {

enum class Device { cpu, gpu, automatic };
enum class ByteClass : std::uint8_t {
    space, newline, identifier, digit, quote, slash, punctuation, non_ascii
};

template<class T>
struct Outcome {
    T value{};
    Device used = Device::cpu;
    std::string error;
    explicit operator bool() const noexcept { return error.empty(); }
};

// These flat, owning stage inputs cross the compiler execution-device boundary.
struct FlowGraph {
    // CSR incoming edges. Offsets have node_count+1 entries. The default empty
    // graph may also leave every column empty.
    std::vector<std::uint32_t> predecessor_offsets;
    std::vector<std::uint32_t> predecessors;
    std::vector<std::uint64_t> generate;
    std::vector<std::uint64_t> kill;
};

struct FlowResult {
    std::vector<std::uint64_t> values;
    // Number of synchronous sweeps, including the final unchanged sweep.
    // An empty graph converges without any sweeps.
    std::uint32_t rounds = 0;
    // Actual CPU transfer evaluations and predecessor reads. No GPU
    // measurement is claimed by these counters.
    std::uint64_t node_visits = 0;
    std::uint64_t edge_visits = 0;
    // Separate CPU scheduler work, not hidden in transfer savings.
    // Node steps: initial enqueue, index prefix/cursor entries, active
    // dequeue, changed commits, and actual successor enqueues.
    // Edge steps: reverse-index passes and successor dispatch visits.
    std::uint64_t schedule_node_steps = 0;
    std::uint64_t schedule_edge_steps = 0;
};

bool valid_graph(const FlowGraph& graph, std::string& error);
bool gpu_backend_built() noexcept;
Outcome<std::vector<ByteClass>> classify_cpu(const std::string& source);
Outcome<std::vector<ByteClass>> classify_gpu(const std::string& source);
Outcome<FlowResult> flow_cpu(const FlowGraph&, std::uint32_t maximum_rounds);
Outcome<FlowResult> flow_gpu(const FlowGraph&, std::uint32_t maximum_rounds);
Outcome<std::vector<ByteClass>> classify(const std::string& source, Device requested);
Outcome<FlowResult> solve_flow(const FlowGraph&, Device requested, std::uint32_t maximum_rounds);

} } // namespace cxc::gpu_compile
