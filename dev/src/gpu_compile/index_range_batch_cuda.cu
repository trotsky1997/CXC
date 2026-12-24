#include "index_range_batch.hpp"
#include <cuda_runtime.h>
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <vector>

namespace cxc { namespace gpu_compile {
namespace {

struct PackedIndexRangeQuery {
    std::int64_t minimum_offset;
    std::int64_t maximum_offset;
    std::uint64_t slot_bytes;
    std::uint8_t known_offset;
    std::uint8_t known_size;
    std::uint8_t reserved[6];
};

__global__ void index_range_kernel(PackedIndexRangeQuery const* queries,
                                   std::uint8_t* results,
                                   std::size_t count) {
    const std::size_t stride = std::size_t(blockDim.x) * gridDim.x;
    for (std::size_t i = std::size_t(blockIdx.x) * blockDim.x + threadIdx.x;
         i < count; i += stride) {
        PackedIndexRangeQuery const p = queries[i];
        IndexRangeQuery q;
        q.minimum_offset = p.minimum_offset;
        q.maximum_offset = p.maximum_offset;
        q.slot_bytes = p.slot_bytes;
        q.known_offset = p.known_offset != 0;
        q.known_size = p.known_size != 0;
        results[i] = static_cast<std::uint8_t>(classify_index_range(q));
    }
}

struct Allocation {
    void* pointer = nullptr;
    Allocation() = default;
    Allocation(const Allocation&) = delete;
    Allocation& operator=(const Allocation&) = delete;
    ~Allocation() {
        if (pointer) {
            cudaFree(pointer);
        }
    }
};

bool succeeded(cudaError_t status, char const* operation, std::string& error) {
    if (status == cudaSuccess) {
        return true;
    }
    error = std::string(operation) + ": " + cudaGetErrorString(status);
    return false;
}

Outcome<std::vector<IndexRangeStatus>> failure(char const* message) {
    Outcome<std::vector<IndexRangeStatus>> out;
    out.used = Device::gpu;
    out.error = message;
    return out;
}

} // namespace

Outcome<std::vector<IndexRangeStatus>> classify_index_ranges_gpu(
    std::vector<IndexRangeQuery> const& queries) {
    Outcome<std::vector<IndexRangeStatus>> out;
    out.used = Device::gpu;
    if (queries.empty()) {
        return out;
    }

    if (queries.size() > std::numeric_limits<std::size_t>::max() / sizeof(PackedIndexRangeQuery)) {
        return failure("index range query batch is too large");
    }

    std::vector<PackedIndexRangeQuery> packed;
    packed.reserve(queries.size());
    for (std::size_t i = 0; i < queries.size(); ++i) {
        IndexRangeQuery const& q = queries[i];
        PackedIndexRangeQuery p{};
        p.minimum_offset = q.minimum_offset;
        p.maximum_offset = q.maximum_offset;
        p.slot_bytes = q.slot_bytes;
        p.known_offset = q.known_offset ? 1 : 0;
        p.known_size = q.known_size ? 1 : 0;
        packed.push_back(p);
    }

    Allocation d_queries;
    Allocation d_results;
    if (!succeeded(cudaMalloc(&d_queries.pointer, packed.size() * sizeof(PackedIndexRangeQuery)),
                   "allocate index range queries", out.error) ||
        !succeeded(cudaMalloc(&d_results.pointer, packed.size() * sizeof(std::uint8_t)),
                   "allocate index range results", out.error) ||
        !succeeded(cudaMemcpy(d_queries.pointer, packed.data(),
                              packed.size() * sizeof(PackedIndexRangeQuery),
                              cudaMemcpyHostToDevice),
                   "upload index range queries", out.error)) {
        return out;
    }

    const unsigned threads = 256;
    const unsigned blocks = static_cast<unsigned>(
        std::min<std::size_t>((packed.size() + threads - 1) / threads, 65535));
    index_range_kernel<<<blocks, threads>>>(
        static_cast<PackedIndexRangeQuery const*>(d_queries.pointer),
        static_cast<std::uint8_t*>(d_results.pointer),
        packed.size());
    if (!succeeded(cudaGetLastError(), "launch index range classification", out.error)) {
        return out;
    }

    std::vector<std::uint8_t> raw(packed.size());
    if (!succeeded(cudaMemcpy(raw.data(), d_results.pointer,
                              raw.size() * sizeof(std::uint8_t),
                              cudaMemcpyDeviceToHost),
                   "download index range results", out.error)) {
        return out;
    }

    out.value.reserve(raw.size());
    for (std::size_t i = 0; i < raw.size(); ++i) {
        out.value.push_back(static_cast<IndexRangeStatus>(raw[i]));
    }
    return out;
}

} } // namespace cxc::gpu_compile
