#include "lexical_comment_boundaries.hpp"

#include <limits>
#ifdef CXC_GPU_CUDA
#include <cuda_runtime.h>
#define CXC_COMMENT_HD __host__ __device__
#else
#define CXC_COMMENT_HD
#endif

namespace cxc { namespace gpu_compile {
namespace {

CXC_COMMENT_HD bool newline(char c) { return c == '\n' || c == '\r'; }
CXC_COMMENT_HD bool horizontal_space(char c) {
    return c == ' ' || c == '\t' || c == '\v' || c == '\f';
}
CXC_COMMENT_HD bool trigraph_third(char c) {
    return c == '=' || c == '/' || c == '\'' || c == '(' || c == ')' ||
           c == '!' || c == '<' || c == '>' || c == '-';
}

// A potential phase 1 substitution or phase 2 splice requires the native
// reader. Include whitespace before a newline for hosted source extensions.
CXC_COMMENT_HD bool translation_at(const char* s, std::size_t n, std::size_t i) {
    if (s[i] == '?' && n - i >= 3 && s[i + 1] == '?' && trigraph_third(s[i + 2]))
        return true;
    if (s[i] != '\\') return false;
    std::size_t j = i + 1;
    while (j < n && horizontal_space(s[j])) ++j;
    return j < n && newline(s[j]);
}

CXC_COMMENT_HD CommentBoundary find_boundary(
    const char* s, std::size_t n, const LexicalState* states,
    std::size_t raw_limit, CommentQuery q) {
    const std::size_t b = q.begin;
    if (b >= n || n - b < 2 || s[b] != '/' ||
        (q.kind != CommentKind::line && q.kind != CommentKind::block) ||
        (q.kind == CommentKind::line ? s[b + 1] != '/' : s[b + 1] != '*'))
        return {b, CommentEndStatus::invalid_start};
    if (b >= raw_limit || raw_limit - b < 2)
        return {b, CommentEndStatus::unsupported};

    // The state pass can assign delimiter bytes to either adjacent region.
    // Require at least one opener byte to belong to the requested region.
    const auto expected = q.kind == CommentKind::line ? LexicalState::line_comment
                                                     : LexicalState::block_comment;
    if (states[b] != expected && states[b + 1] != expected)
        return {b, CommentEndStatus::unsupported};

    std::size_t i = b + 2;
    while (i < n) {
        if (i >= raw_limit || translation_at(s, n, i))
            return {i, CommentEndStatus::unsupported};
        if (q.kind == CommentKind::line && newline(s[i])) {
            // A bare CR has implementation-dependent translation behavior.
            if (s[i] == '\r' && (n - i < 2 || s[i + 1] != '\n'))
                return {i, CommentEndStatus::unsupported};
            return {i, CommentEndStatus::complete};
        }
        if (q.kind == CommentKind::block && s[i] == '*' && n - i >= 2 && s[i + 1] == '/') {
            if (raw_limit - i < 2) return {i, CommentEndStatus::unsupported};
            return {i + 2, CommentEndStatus::complete};
        }
        if (states[i] != expected || states[i] == LexicalState::escaped_newline)
            return {i, CommentEndStatus::unsupported};
        ++i;
    }
    if (q.kind == CommentKind::line) return {n, CommentEndStatus::line_eof};
    return {n, CommentEndStatus::unterminated_block};
}

bool check_columns(const std::string& s, const LexicalStateColumns& c, std::string& error) {
    if (c.states.size() != s.size()) {
        error = "lexical state count must match source byte count";
        return false;
    }
    for (const auto& u : c.unsupported) {
        if (u.offset > s.size()) {
            error = "unsupported offset exceeds source size";
            return false;
        }
    }
    return true;
}

std::size_t raw_string_limit(const LexicalStateColumns& c) {
    std::size_t limit = c.states.size();
    for (const auto& u : c.unsupported)
        if (u.kind == LexicalUnsupportedKind::raw_string_literal && u.offset < limit)
            limit = u.offset;
    // The conservative ordinary-string state may be unreliable after a raw
    // string. Directive markers are preserved for the native directive layer.
    return limit;
}

#ifdef CXC_GPU_CUDA
__global__ void boundary_kernel(const char* source, std::size_t n,
    const LexicalState* states, std::size_t limit, const CommentQuery* queries,
    std::size_t count, CommentBoundary* output) {
    const std::size_t i = static_cast<std::size_t>(blockIdx.x) * blockDim.x + threadIdx.x;
    if (i < count) output[i] = find_boundary(source, n, states, limit, queries[i]);
}

template<class T> struct DeviceBuffer {
    T* ptr = nullptr;
    DeviceBuffer() = default;
    DeviceBuffer(const DeviceBuffer&) = delete;
    DeviceBuffer& operator=(const DeviceBuffer&) = delete;
    ~DeviceBuffer() { if (ptr) cudaFree(ptr); }
    cudaError_t allocate(std::size_t count) {
        if (count > std::numeric_limits<std::size_t>::max() / sizeof(T))
            return cudaErrorInvalidValue;
        return cudaMalloc(reinterpret_cast<void**>(&ptr), count * sizeof(T));
    }
};
#endif
} // namespace

Outcome<CommentBoundaries> comment_boundaries_cpu(const std::string& source,
    const LexicalStateColumns& columns, const std::vector<CommentQuery>& queries) {
    Outcome<CommentBoundaries> result;
    result.used = Device::cpu;
    if (!check_columns(source, columns, result.error)) return result;
    result.value.unsupported = columns.unsupported;
    result.value.boundaries.reserve(queries.size());
    const auto limit = raw_string_limit(columns);
    for (const auto q : queries)
        result.value.boundaries.push_back(find_boundary(source.data(), source.size(),
                                                        columns.states.data(), limit, q));
    return result;
}

Outcome<CommentBoundaries> comment_boundaries_gpu(const std::string& source,
    const LexicalStateColumns& columns, const std::vector<CommentQuery>& queries) {
    Outcome<CommentBoundaries> result;
    result.used = Device::gpu;
    if (!check_columns(source, columns, result.error)) return result;
#ifdef CXC_GPU_CUDA
    if (queries.empty()) {
        result.value.unsupported = columns.unsupported;
        return result;
    }
    // A grid dimension must fit the CUDA x dimension. Reject oversized
    // batches before narrowing the launch dimensions.
    constexpr std::size_t threads = 128;
    const auto blocks = 1 + (queries.size() - 1) / threads;
    if (blocks > 2147483647u) {
        result.error = "comment query batch exceeds CUDA grid limit";
        return result;
    }
    DeviceBuffer<char> d_source;
    DeviceBuffer<LexicalState> d_states;
    DeviceBuffer<CommentQuery> d_queries;
    DeviceBuffer<CommentBoundary> d_output;
    cudaError_t err = cudaSuccess;
    auto step = [&](cudaError_t e) { if (err == cudaSuccess) err = e; };
    if (!source.empty()) {
        step(d_source.allocate(source.size()));
        step(d_states.allocate(columns.states.size()));
    }
    step(d_queries.allocate(queries.size()));
    step(d_output.allocate(queries.size()));
    if (err == cudaSuccess && !source.empty()) {
        step(cudaMemcpy(d_source.ptr, source.data(), source.size(), cudaMemcpyHostToDevice));
        step(cudaMemcpy(d_states.ptr, columns.states.data(),
                        columns.states.size() * sizeof(LexicalState), cudaMemcpyHostToDevice));
    }
    if (err == cudaSuccess)
        step(cudaMemcpy(d_queries.ptr, queries.data(), queries.size() * sizeof(CommentQuery), cudaMemcpyHostToDevice));
    if (err == cudaSuccess) {
        boundary_kernel<<<static_cast<unsigned>(blocks), static_cast<unsigned>(threads)>>>(
            d_source.ptr, source.size(), d_states.ptr, raw_string_limit(columns),
            d_queries.ptr, queries.size(), d_output.ptr);
        step(cudaGetLastError());
    }
    std::vector<CommentBoundary> output(queries.size());
    if (err == cudaSuccess)
        step(cudaMemcpy(output.data(), d_output.ptr, output.size() * sizeof(CommentBoundary), cudaMemcpyDeviceToHost));
    if (err != cudaSuccess) {
        result.error = std::string("CUDA comment boundaries: ") + cudaGetErrorString(err);
        return result;
    }
    result.value.boundaries = std::move(output);
    result.value.unsupported = columns.unsupported;
#else
    (void)queries;
    result.error = "CUDA comment boundaries unavailable";
#endif
    return result;
}

Outcome<CommentBoundaries> comment_boundaries(const std::string& source,
    const LexicalStateColumns& columns, const std::vector<CommentQuery>& queries,
    Device requested) {
    if (requested == Device::cpu) return comment_boundaries_cpu(source, columns, queries);
    auto result = comment_boundaries_gpu(source, columns, queries);
    if (!result && requested == Device::automatic)
        return comment_boundaries_cpu(source, columns, queries);
    return result;
}

} } // namespace cxc::gpu_compile
#undef CXC_COMMENT_HD
