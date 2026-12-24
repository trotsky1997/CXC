#include "gpu_compile/type_shape_equal.hpp"

#include <cuda_runtime.h>
#include <algorithm>
#include <limits>
#include <string>
#include <vector>

namespace cxc { namespace gpu_compile {
namespace {

struct Allocation {
    void* pointer = nullptr;
    Allocation() = default;
    Allocation(Allocation const&) = delete;
    Allocation& operator=(Allocation const&) = delete;
    ~Allocation() { if (pointer) cudaFree(pointer); }
};

bool succeeded(cudaError_t status, char const* operation, std::string& error) {
    if (status == cudaSuccess) return true;
    error = std::string(operation) + ": " + cudaGetErrorString(status);
    return false;
}

__global__ void type_shape_equal_kernel(type_shape_detail::View view,
                                       TypeShapePair const* pairs,
                                       TypeShapeEquality* results, std::size_t count) {
    std::size_t const stride = std::size_t(blockDim.x) * gridDim.x;
    for (std::size_t i = std::size_t(blockIdx.x) * blockDim.x + threadIdx.x;
         i < count; i += stride)
        results[i] = type_shape_detail::compare(view, pairs[i]);
}

bool upload(Allocation& allocation, void const* data, std::size_t bytes,
            char const* operation, std::string& error) {
    if (!bytes) return true;
    return succeeded(cudaMalloc(&allocation.pointer, bytes), operation, error) &&
           succeeded(cudaMemcpy(allocation.pointer, data, bytes, cudaMemcpyHostToDevice), operation, error);
}

} // namespace

Outcome<std::vector<TypeShapeEquality>> type_shape_equal_gpu(TypeShapeBatch const& batch) {
    Outcome<std::vector<TypeShapeEquality>> out;
    out.used = Device::gpu;
    if (batch.pairs.empty()) return out;
    if (batch.rows.size() > std::numeric_limits<std::size_t>::max() / sizeof(TypeShapeRow) ||
        batch.parameter_rows.size() > std::numeric_limits<std::size_t>::max() / sizeof(std::uint32_t) ||
        batch.pairs.size() > std::numeric_limits<std::size_t>::max() / sizeof(TypeShapePair) ||
        batch.pairs.size() > std::numeric_limits<std::size_t>::max() / sizeof(TypeShapeEquality)) {
        out.error = "type shape batch is too large";
        return out;
    }
    Allocation rows, parameters, pairs, results;
    if (!upload(rows, batch.rows.data(), batch.rows.size() * sizeof(TypeShapeRow), "upload type rows", out.error) ||
        !upload(parameters, batch.parameter_rows.data(), batch.parameter_rows.size() * sizeof(std::uint32_t), "upload type parameters", out.error) ||
        !upload(pairs, batch.pairs.data(), batch.pairs.size() * sizeof(TypeShapePair), "upload type pairs", out.error) ||
        !succeeded(cudaMalloc(&results.pointer, batch.pairs.size() * sizeof(TypeShapeEquality)), "allocate type results", out.error))
        return out;
    type_shape_detail::View view{static_cast<TypeShapeRow const*>(rows.pointer), batch.rows.size(),
        static_cast<std::uint32_t const*>(parameters.pointer), batch.parameter_rows.size(), batch.snapshot_id};
    unsigned const threads = 128;
    unsigned const blocks = static_cast<unsigned>(std::min<std::size_t>(1 + (batch.pairs.size() - 1) / threads, 65535));
    type_shape_equal_kernel<<<blocks, threads>>>(view, static_cast<TypeShapePair const*>(pairs.pointer),
        static_cast<TypeShapeEquality*>(results.pointer), batch.pairs.size());
    if (!succeeded(cudaGetLastError(), "launch type shape equality", out.error)) return out;
    std::vector<TypeShapeEquality> values(batch.pairs.size());
    if (!succeeded(cudaMemcpy(values.data(), results.pointer, values.size() * sizeof(TypeShapeEquality),
                              cudaMemcpyDeviceToHost), "download type results", out.error)) return out;
    out.value = std::move(values);
    return out;
}

} } // namespace cxc::gpu_compile
