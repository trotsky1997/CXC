#include "brackets.hpp"
#include <cuda_runtime.h>
#include <algorithm>

namespace cxc { namespace gpu_compile {
namespace {
struct DeviceIssue { std::uint32_t token, group; BracketIssueKind kind; };
// One independent range per thread. Scratch storage has one slot per token,
// so nesting is bounded by the input range rather than a fixed local stack.
__global__ void bracket_kernel(const BracketToken* tokens, const std::uint32_t* offsets,
        std::size_t groups, std::uint32_t* stack_storage, std::uint32_t* matches,
        DeviceIssue* issues, std::uint32_t* issue_counts) {
    const std::size_t stride = std::size_t(blockDim.x) * gridDim.x;
    for (std::size_t group = std::size_t(blockIdx.x) * blockDim.x + threadIdx.x; group < groups; group += stride) {
        const auto begin = offsets[group], end = offsets[group + 1];
        std::uint32_t depth = 0, count = 0;
        for (std::uint32_t i = begin; i < end; ++i) {
            const auto token = tokens[i];
            if (token.side == BracketSide::open) stack_storage[begin + depth++] = i;
            else if (depth == 0)
                issues[begin + count++] = {i, static_cast<std::uint32_t>(group), BracketIssueKind::unmatched_close};
            else {
                const auto opener = stack_storage[begin + --depth];
                if (tokens[opener].delimiter != token.delimiter)
                    issues[begin + count++] = {i, static_cast<std::uint32_t>(group), BracketIssueKind::mismatched_close};
                else { matches[opener] = i; matches[i] = opener; }
            }
        }
        for (std::uint32_t j = 0; j < depth; ++j)
            issues[begin + count++] = {stack_storage[begin + j], static_cast<std::uint32_t>(group), BracketIssueKind::unmatched_open};
        issue_counts[group] = count;
    }
}
struct Allocation {
    void* pointer = nullptr;
    ~Allocation() { if (pointer) cudaFree(pointer); }
    Allocation() = default;
    Allocation(const Allocation&) = delete;
    Allocation& operator=(const Allocation&) = delete;
};
bool succeeded(cudaError_t e, const char* op, std::string& error) {
    if (e == cudaSuccess) return true;
    error = std::string(op) + ": " + cudaGetErrorString(e); return false;
}
}
Outcome<BracketResult> brackets_gpu(const BracketBatch& batch) {
    Outcome<BracketResult> out; out.used = Device::gpu;
    if (!valid_bracket_batch(batch, out.error)) return out;
    out.value.match_indices.assign(batch.tokens.size(), UINT32_MAX);
    const auto groups = batch.group_offsets.size() - 1;
    if (batch.tokens.empty()) return out;
    Allocation d_tokens, d_offsets, d_stack, d_matches, d_issues, d_counts;
    const auto token_bytes = batch.tokens.size() * sizeof(BracketToken);
    const auto index_bytes = batch.tokens.size() * sizeof(std::uint32_t);
    const auto issue_bytes = batch.tokens.size() * sizeof(DeviceIssue);
    const auto offset_bytes = batch.group_offsets.size() * sizeof(std::uint32_t);
    const auto count_bytes = groups * sizeof(std::uint32_t);
    if (!succeeded(cudaMalloc(&d_tokens.pointer, token_bytes), "allocate bracket tokens", out.error) ||
        !succeeded(cudaMalloc(&d_offsets.pointer, offset_bytes), "allocate bracket ranges", out.error) ||
        !succeeded(cudaMalloc(&d_stack.pointer, index_bytes), "allocate bracket stack", out.error) ||
        !succeeded(cudaMalloc(&d_matches.pointer, index_bytes), "allocate bracket matches", out.error) ||
        !succeeded(cudaMalloc(&d_issues.pointer, issue_bytes), "allocate bracket issues", out.error) ||
        !succeeded(cudaMalloc(&d_counts.pointer, count_bytes), "allocate bracket issue counts", out.error) ||
        !succeeded(cudaMemcpy(d_tokens.pointer, batch.tokens.data(), token_bytes, cudaMemcpyHostToDevice), "upload bracket tokens", out.error) ||
        !succeeded(cudaMemcpy(d_offsets.pointer, batch.group_offsets.data(), offset_bytes, cudaMemcpyHostToDevice), "upload bracket ranges", out.error) ||
        !succeeded(cudaMemset(d_matches.pointer, 0xff, index_bytes), "initialize bracket matches", out.error)) {
        out.value = {}; return out;
    }
    const unsigned threads = 128;
    const unsigned blocks = static_cast<unsigned>(std::min<std::size_t>((groups + threads - 1) / threads, 65535));
    bracket_kernel<<<blocks, threads>>>(static_cast<BracketToken*>(d_tokens.pointer), static_cast<std::uint32_t*>(d_offsets.pointer), groups,
        static_cast<std::uint32_t*>(d_stack.pointer), static_cast<std::uint32_t*>(d_matches.pointer),
        static_cast<DeviceIssue*>(d_issues.pointer), static_cast<std::uint32_t*>(d_counts.pointer));
    if (!succeeded(cudaGetLastError(), "launch bracket matching", out.error)) { out.value = {}; return out; }
    std::vector<DeviceIssue> issues(batch.tokens.size());
    std::vector<std::uint32_t> counts(groups);
    if (!succeeded(cudaMemcpy(out.value.match_indices.data(), d_matches.pointer, index_bytes, cudaMemcpyDeviceToHost), "download bracket matches", out.error) ||
        !succeeded(cudaMemcpy(issues.data(), d_issues.pointer, issue_bytes, cudaMemcpyDeviceToHost), "download bracket issues", out.error) ||
        !succeeded(cudaMemcpy(counts.data(), d_counts.pointer, count_bytes, cudaMemcpyDeviceToHost), "download bracket issue counts", out.error)) {
        out.value = {}; return out;
    }
    for (std::size_t group = 0; group < groups; ++group)
        for (std::uint32_t i = 0; i < counts[group]; ++i) {
            const auto& issue = issues[batch.group_offsets[group] + i];
            out.value.issues.push_back({issue.token, issue.group, batch.tokens[issue.token].source_offset, issue.kind});
        }
    return out;
}
} }
