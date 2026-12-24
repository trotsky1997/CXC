#include "name_lookup.hpp"
#include <cuda_runtime.h>
#include <string>

namespace cxc { namespace gpu_compile {
namespace {
__global__ void lookup_kernel(const SymbolRow* rows, std::size_t row_count,
        const std::uint32_t* parents, std::size_t scope_count,
        const LookupQuery* queries, std::size_t query_count, LookupResult* results) {
    const std::size_t i = static_cast<std::size_t>(blockIdx.x) * blockDim.x + threadIdx.x;
    if (i < query_count) results[i] = lookup_one(rows, row_count, parents, scope_count, queries[i]);
}

bool ok(cudaError_t e, std::string& error) {
    if (e == cudaSuccess) return true;
    error = cudaGetErrorString(e);
    return false;
}
template<class T> bool copy_to_device(T*& dst, const std::vector<T>& src, std::string& error) {
    dst = nullptr;
    if (src.empty()) return true;
    if (!ok(cudaMalloc(reinterpret_cast<void**>(&dst), src.size() * sizeof(T)), error)) return false;
    return ok(cudaMemcpy(dst, src.data(), src.size() * sizeof(T), cudaMemcpyHostToDevice), error);
}
}

Outcome<std::vector<LookupResult>> lookup_gpu(const std::vector<SymbolRow>& rows,
        const std::vector<std::uint32_t>& parents, const std::vector<LookupQuery>& queries) {
    Outcome<std::vector<LookupResult>> out;
    out.used = Device::gpu;
    if (queries.empty()) return out;
    std::string error;
    SymbolRow* d_rows = nullptr;
    std::uint32_t* d_parents = nullptr;
    LookupQuery* d_queries = nullptr;
    LookupResult* d_results = nullptr;
    auto cleanup = [&] { cudaFree(d_rows); cudaFree(d_parents); cudaFree(d_queries); cudaFree(d_results); };
    if (!copy_to_device(d_rows, rows, error) || !copy_to_device(d_parents, parents, error) ||
        !copy_to_device(d_queries, queries, error) ||
        !ok(cudaMalloc(reinterpret_cast<void**>(&d_results), queries.size() * sizeof(LookupResult)), error)) {
        cleanup(); out.error = error; return out;
    }
    constexpr unsigned threads = 128;
    const unsigned blocks = static_cast<unsigned>((queries.size() + threads - 1) / threads);
    lookup_kernel<<<blocks, threads>>>(d_rows, rows.size(), d_parents, parents.size(), d_queries, queries.size(), d_results);
    if (!ok(cudaGetLastError(), error) || !ok(cudaDeviceSynchronize(), error)) {
        cleanup(); out.error = error; return out;
    }
    out.value.resize(queries.size());
    if (!ok(cudaMemcpy(out.value.data(), d_results, out.value.size() * sizeof(LookupResult), cudaMemcpyDeviceToHost), error)) {
        cleanup(); out.value.clear(); out.error = error; return out;
    }
    cleanup();
    for (const auto& r : out.value) if (r.state == LookupState::invalid_scope || r.state == LookupState::invalid_parent || r.state == LookupState::cycle) {
        out.value.clear();
        out.error = r.state == LookupState::invalid_scope ? "lookup scope is out of range" :
                    r.state == LookupState::invalid_parent ? "scope parent is out of range" : "scope parent cycle detected";
        break;
    }
    return out;
}
} } // namespace cxc::gpu_compile
