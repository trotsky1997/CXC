#include "scope_name_queries.hpp"
#include <cuda_runtime.h>

#include <algorithm>
#include <limits>
#include <string>

namespace cxc { namespace gpu_compile {
namespace {

__global__ void scope_name_queries_kernel(
    const SymbolRow* rows, std::size_t row_count,
    const std::uint32_t* parents, const std::uint32_t* flags,
    std::size_t scope_count, std::size_t name_count,
    const LookupQuery* queries, std::size_t query_count, std::size_t capacity,
    ScopeNameResult* results, std::uint32_t* symbols) {
    const std::size_t stride = static_cast<std::size_t>(gridDim.x) * blockDim.x;
    for (std::size_t i = static_cast<std::size_t>(blockIdx.x) * blockDim.x + threadIdx.x;
         i < query_count; i += stride) {
        results[i] = scope_name_query_one(rows, row_count, parents, flags, scope_count,
            name_count, queries[i], capacity ? symbols + i * capacity : nullptr, capacity);
    }
}

bool cuda_ok(cudaError_t status, std::string& error) {
    if (status == cudaSuccess) return true;
    error = cudaGetErrorString(status);
    return false;
}

template<class T> class DeviceBuffer {
public:
    T* data = nullptr;
    DeviceBuffer() = default;
    DeviceBuffer(const DeviceBuffer&) = delete;
    DeviceBuffer& operator=(const DeviceBuffer&) = delete;
    ~DeviceBuffer() { if (data) cudaFree(data); }

    bool allocate(std::size_t count, std::string& error) {
        if (!count) return true;
        if (count > std::numeric_limits<std::size_t>::max() / sizeof(T)) {
            error = "device allocation size overflow";
            return false;
        }
        return cuda_ok(cudaMalloc(reinterpret_cast<void**>(&data), count * sizeof(T)), error);
    }

    bool upload(const std::vector<T>& values, std::string& error) {
        if (!allocate(values.size(), error)) return false;
        return values.empty() || cuda_ok(cudaMemcpy(data, values.data(), values.size() * sizeof(T),
                                                     cudaMemcpyHostToDevice), error);
    }

    bool download(std::vector<T>& values, std::string& error) const {
        return values.empty() || cuda_ok(cudaMemcpy(values.data(), data, values.size() * sizeof(T),
                                                     cudaMemcpyDeviceToHost), error);
    }
};

} // namespace

Outcome<ScopeNameBatch> scope_name_queries_gpu(
    const ScopeColumns& columns, const std::vector<LookupQuery>& queries,
    std::size_t capacity) {
    Outcome<ScopeNameBatch> out;
    out.used = Device::gpu;
    std::vector<std::uint32_t> flags;
    if (!scope_query_detail::prepare(columns, queries.size(), capacity, flags, out.value, out.error))
        return out;
    if (queries.empty()) return out;

    DeviceBuffer<SymbolRow> rows;
    DeviceBuffer<std::uint32_t> parents, device_flags, symbols;
    DeviceBuffer<LookupQuery> device_queries;
    DeviceBuffer<ScopeNameResult> results;
    if (!rows.upload(columns.rows, out.error) ||
        !parents.upload(columns.parents, out.error) ||
        !device_flags.upload(flags, out.error) ||
        !device_queries.upload(queries, out.error) ||
        !results.allocate(queries.size(), out.error) ||
        !symbols.allocate(out.value.symbols.size(), out.error)) {
        out.value = {};
        return out;
    }
    constexpr unsigned threads = 128;
    const unsigned blocks = static_cast<unsigned>(std::min<std::size_t>(
        65535, 1 + (queries.size() - 1) / threads));
    // Initialize unused slots so the entire returned buffer has defined contents.
    if (symbols.data && !cuda_ok(cudaMemset(symbols.data, 0,
            out.value.symbols.size() * sizeof(std::uint32_t)), out.error)) {
        out.value = {};
        return out;
    }
    scope_name_queries_kernel<<<blocks, threads>>>(rows.data, columns.rows.size(), parents.data,
        device_flags.data, columns.parents.size(), columns.names.size(), device_queries.data,
        queries.size(), capacity, results.data, symbols.data);
    if (!cuda_ok(cudaGetLastError(), out.error) ||
        !cuda_ok(cudaDeviceSynchronize(), out.error) ||
        !results.download(out.value.results, out.error) ||
        !symbols.download(out.value.symbols, out.error)) {
        out.value = {};
    }
    return out;
}

} } // namespace cxc::gpu_compile
