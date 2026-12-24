#include "reachability.hpp"

#include <limits>
#include <string>

namespace cxc { namespace gpu_compile {
bool valid_reachability_input(const std::vector<std::uint32_t>& offsets,
               const std::vector<std::uint32_t>& predecessors,
               const std::vector<std::uint32_t>& entries,
               std::uint32_t maximum_rounds, std::string& error) {
    if (maximum_rounds == 0) {
        error = "maximum_rounds must be greater than zero";
        return false;
    }
    if (offsets.empty()) {
        error = "CSR offsets must contain at least the initial zero";
        return false;
    }
    const std::size_t count = offsets.size() - 1;
    if (count > std::numeric_limits<std::uint32_t>::max() || offsets.front() != 0 ||
        offsets.back() != predecessors.size()) {
        error = "invalid CSR bounds";
        return false;
    }
    for (std::size_t i = 1; i < offsets.size(); ++i) {
        if (offsets[i] < offsets[i - 1] || offsets[i] > predecessors.size()) {
            error = "invalid CSR offsets";
            return false;
        }
    }
    for (const auto node : predecessors) {
        if (node >= count) {
            error = "predecessor index out of range";
            return false;
        }
    }
    for (const auto entry : entries) {
        if (entry >= count) {
            error = "entry index out of range";
            return false;
        }
    }
    error.clear();
    return true;
}

Outcome<ReachabilityResult> reachability_cpu(
    const std::vector<std::uint32_t>& offsets,
    const std::vector<std::uint32_t>& predecessors,
    const std::vector<std::uint32_t>& entries,
    std::uint32_t maximum_rounds) {
    Outcome<ReachabilityResult> result;
    result.used = Device::cpu;
    std::string error;
    if (!valid_reachability_input(offsets, predecessors, entries, maximum_rounds, error)) {
        result.error = error;
        return result;
    }

    const std::size_t count = offsets.size() - 1;
    result.value.reachable.assign(count, 0);
    std::vector<std::uint32_t> frontier;
    frontier.reserve(entries.size());
    for (const auto entry : entries) {
        if (!result.value.reachable[entry]) {
            result.value.reachable[entry] = 1;
            frontier.push_back(entry);
        }
    }
    if (frontier.empty()) return result;

    std::vector<std::vector<std::uint32_t>> successors(count);
    for (std::uint32_t node = 0; node < count; ++node)
        for (std::uint32_t edge = offsets[node]; edge < offsets[node + 1]; ++edge)
            successors[predecessors[edge]].push_back(node);

    std::vector<std::uint32_t> next;
    for (std::uint32_t round = 0; round < maximum_rounds; ++round) {
        next.clear();
        for (const auto node : frontier) {
            for (const auto successor : successors[node]) {
                if (!result.value.reachable[successor]) {
                    result.value.reachable[successor] = 1;
                    next.push_back(successor);
                }
            }
        }
        result.value.rounds = round + 1;
        if (next.empty()) return result;
        frontier.swap(next);
    }
    result.error = "reachability did not converge within maximum_rounds";
    result.value = ReachabilityResult{};
    return result;
}

#ifndef CXC_GPU_CUDA
Outcome<ReachabilityResult> reachability_gpu(
    const std::vector<std::uint32_t>&,
    const std::vector<std::uint32_t>&,
    const std::vector<std::uint32_t>&,
    std::uint32_t) {
    Outcome<ReachabilityResult> result;
    result.used = Device::gpu;
    result.error = "GPU backend unavailable";
    return result;
}
#endif

Outcome<ReachabilityResult> reachability(
    const std::vector<std::uint32_t>& offsets,
    const std::vector<std::uint32_t>& predecessors,
    const std::vector<std::uint32_t>& entries,
    Device requested,
    std::uint32_t maximum_rounds) {
    if (requested == Device::cpu)
        return reachability_cpu(offsets, predecessors, entries, maximum_rounds);
    auto accelerated = reachability_gpu(offsets, predecessors, entries, maximum_rounds);
    if (requested == Device::gpu || accelerated) return accelerated;
    auto fallback = reachability_cpu(offsets, predecessors, entries, maximum_rounds);
    fallback.used = Device::cpu;
    return fallback;
}

} } // namespace cxc::gpu_compile
