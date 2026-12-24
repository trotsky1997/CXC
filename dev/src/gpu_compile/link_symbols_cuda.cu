#include "link_symbols.hpp"
#if defined(CXC_GPU_CUDA) || defined(CXC_LINK_SYMBOLS_CUDA)
#include <cuda_runtime.h>
#include <limits>
#include <unordered_set>

namespace cxc { namespace gpu_compile {
namespace {
__global__ void link_symbols_kernel(const LinkCandidate* candidates, std::size_t count,
        const std::uint32_t* names, std::size_t name_count, LinkResult* results) {
    const std::size_t i = static_cast<std::size_t>(blockIdx.x) * blockDim.x + threadIdx.x;
    if (i < name_count) results[i] = link_symbol_one(candidates, count, names[i]);
}

struct DeviceBuffers {
    LinkCandidate* candidates = nullptr;
    std::uint32_t* names = nullptr;
    LinkResult* results = nullptr;
    ~DeviceBuffers() {
        if (results) cudaFree(results);
        if (names) cudaFree(names);
        if (candidates) cudaFree(candidates);
    }
};

bool cuda_ok(cudaError_t status, std::string& error) {
    if (status == cudaSuccess) return true;
    error = cudaGetErrorString(status);
    return false;
}

template<class T>
bool allocate(T*& p, std::size_t count, std::string& error) {
    if (count > std::numeric_limits<std::size_t>::max() / sizeof(T)) {
        error = "CUDA buffer size overflow";
        return false;
    }
    return cuda_ok(cudaMalloc(reinterpret_cast<void**>(&p), count * sizeof(T)), error);
}
}

bool link_cuda_built() noexcept { return true; }

Outcome<std::vector<LinkResult>> link_symbols_gpu(const std::vector<LinkCandidate>& candidates) {
    Outcome<std::vector<LinkResult>> out;
    out.used = Device::gpu;
    if (!valid_link_candidates(candidates, out.error)) return out;
    std::vector<std::uint32_t> names;
    std::unordered_set<std::uint32_t> seen;
    for (const auto& c : candidates)
        if (seen.insert(c.name_id).second) names.push_back(c.name_id);
    if (names.empty()) return out;

    int device = 0;
    cudaDeviceProp properties{};
    if (!cuda_ok(cudaGetDevice(&device), out.error) ||
        !cuda_ok(cudaGetDeviceProperties(&properties, device), out.error)) return out;
    constexpr unsigned threads = 128;
    const std::size_t blocks = 1 + (names.size() - 1) / threads;
    if (blocks > static_cast<std::size_t>(properties.maxGridSize[0]) ||
        threads > static_cast<unsigned>(properties.maxThreadsPerBlock)) {
        out.error = "CUDA launch exceeds device limits";
        return out;
    }
    DeviceBuffers buffers;
    if (!allocate(buffers.candidates, candidates.size(), out.error) ||
        !allocate(buffers.names, names.size(), out.error) ||
        !allocate(buffers.results, names.size(), out.error) ||
        !cuda_ok(cudaMemcpy(buffers.candidates, candidates.data(), candidates.size() * sizeof(LinkCandidate), cudaMemcpyHostToDevice), out.error) ||
        !cuda_ok(cudaMemcpy(buffers.names, names.data(), names.size() * sizeof(std::uint32_t), cudaMemcpyHostToDevice), out.error)) return out;

    link_symbols_kernel<<<static_cast<unsigned>(blocks), threads>>>(buffers.candidates,
        candidates.size(), buffers.names, names.size(), buffers.results);
    if (!cuda_ok(cudaGetLastError(), out.error) || !cuda_ok(cudaDeviceSynchronize(), out.error)) return out;
    out.value.resize(names.size());
    if (!cuda_ok(cudaMemcpy(out.value.data(), buffers.results, names.size() * sizeof(LinkResult), cudaMemcpyDeviceToHost), out.error))
        out.value.clear();
    return out;
}

} } // namespace cxc::gpu_compile
#endif
