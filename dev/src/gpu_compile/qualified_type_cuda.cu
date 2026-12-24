#include "qualified_type_cuda.hpp"
#include <cuda_runtime.h>
#include <algorithm>
#include <cstddef>
#include <limits>
#include <string>
#include <vector>

namespace cxc { namespace gpu_compile {
namespace {

struct PackedQuery {
    std::uint64_t source_base;
    std::uint64_t target_base;
    std::uint64_t source_pointer_offset;
    std::uint64_t target_pointer_offset;
    std::uint32_t source_depth;
    std::uint32_t target_depth;
    std::uint8_t source_base_qualifier;
    std::uint8_t target_base_qualifier;
    std::uint8_t source_reference;
    std::uint8_t target_reference;
    std::uint8_t source_form;
    std::uint8_t target_form;
    std::uint8_t kind;
};

struct PackedResult { std::uint8_t state; std::uint8_t compatible; };

__device__ unsigned qualifier_bits(std::uint8_t q) { return static_cast<unsigned>(q); }

__device__ std::uint8_t packed_qualifier(std::uint64_t const* values,
                                          std::uint64_t offset,
                                          std::uint8_t base,
                                          std::uint32_t level) {
    return level == 0 ? base : static_cast<std::uint8_t>(values[offset + level - 1]);
}

__device__ std::uint8_t type_state(std::uint64_t base, std::uint8_t base_q,
                                   std::uint64_t const* qualifiers,
                                   std::uint64_t offset, std::uint32_t depth,
                                   std::uint8_t reference, std::uint8_t form) {
    if (form != static_cast<std::uint8_t>(QualifiedTypeForm::flattened))
        return static_cast<std::uint8_t>(QualifiedQueryState::unsupported_form);
    if (base == 0) return static_cast<std::uint8_t>(QualifiedQueryState::unknown_type);
    if (qualifier_bits(base_q) > 3)
        return static_cast<std::uint8_t>(QualifiedQueryState::invalid_qualifiers);
    for (std::uint32_t i = 0; i < depth; ++i)
        if (qualifier_bits(static_cast<std::uint8_t>(qualifiers[offset + i])) > 3)
            return static_cast<std::uint8_t>(QualifiedQueryState::invalid_qualifiers);
    if (reference > static_cast<std::uint8_t>(ReferenceKind::rvalue))
        return static_cast<std::uint8_t>(QualifiedQueryState::invalid_reference);
    return static_cast<std::uint8_t>(QualifiedQueryState::ok);
}

__global__ void qualified_kernel(PackedQuery const* queries,
                                 std::uint64_t const* qualifiers,
                                 PackedResult* results, std::size_t count) {
    const std::size_t stride = std::size_t(blockDim.x) * gridDim.x;
    for (std::size_t i = std::size_t(blockIdx.x) * blockDim.x + threadIdx.x;
         i < count; i += stride) {
        PackedQuery const q = queries[i];
        PackedResult r{static_cast<std::uint8_t>(QualifiedQueryState::ok), 0};
        if (q.kind != static_cast<std::uint8_t>(QualifiedQueryKind::type_equality) &&
            q.kind != static_cast<std::uint8_t>(QualifiedQueryKind::qualification_conversion)) {
            r.state = static_cast<std::uint8_t>(QualifiedQueryState::invalid_query);
            results[i] = r;
            continue;
        }
        r.state = type_state(q.source_base, q.source_base_qualifier, qualifiers,
                             q.source_pointer_offset, q.source_depth,
                             q.source_reference, q.source_form);
        if (r.state != static_cast<std::uint8_t>(QualifiedQueryState::ok)) {
            results[i] = r; continue;
        }
        r.state = type_state(q.target_base, q.target_base_qualifier, qualifiers,
                             q.target_pointer_offset, q.target_depth,
                             q.target_reference, q.target_form);
        if (r.state != static_cast<std::uint8_t>(QualifiedQueryState::ok)) {
            results[i] = r; continue;
        }
        if (q.source_base != q.target_base || q.source_reference != q.target_reference ||
            q.source_depth != q.target_depth) {
            results[i] = r; continue;
        }
        if (q.kind == static_cast<std::uint8_t>(QualifiedQueryKind::type_equality)) {
            r.compatible = q.source_base_qualifier == q.target_base_qualifier;
            for (std::uint32_t level = 0; level < q.source_depth && r.compatible; ++level)
                r.compatible = qualifiers[q.source_pointer_offset + level] ==
                               qualifiers[q.target_pointer_offset + level];
        } else {
            const bool ignore_outer = q.source_reference == static_cast<std::uint8_t>(ReferenceKind::none);
            const std::uint32_t last = ignore_outer && q.source_depth != 0 ? q.source_depth - 1 : q.source_depth;
            if (ignore_outer && q.source_depth == 0) {
                r.compatible = 1;
            } else {
                r.compatible = 1;
                for (std::uint32_t level = 0; level <= last && r.compatible; ++level) {
                    const unsigned from = qualifier_bits(packed_qualifier(qualifiers, q.source_pointer_offset,
                                                                           q.source_base_qualifier, level));
                    const unsigned to = qualifier_bits(packed_qualifier(qualifiers, q.target_pointer_offset,
                                                                         q.target_base_qualifier, level));
                    if ((from & to) != from) { r.compatible = 0; break; }
                    if (from != to) {
                        for (std::uint32_t intervening = level + 1; intervening <= last; ++intervening) {
                            if ((qualifier_bits(packed_qualifier(qualifiers, q.target_pointer_offset,
                                                                 q.target_base_qualifier, intervening)) & 1u) == 0) {
                                r.compatible = 0; break;
                            }
                        }
                    }
                }
            }
        }
        results[i] = r;
    }
}

struct Allocation {
    void* pointer = nullptr;
    Allocation() = default;
    Allocation(const Allocation&) = delete;
    Allocation& operator=(const Allocation&) = delete;
    ~Allocation() { if (pointer) cudaFree(pointer); }
};

bool succeeded(cudaError_t status, char const* operation, std::string& error) {
    if (status == cudaSuccess) return true;
    error = std::string(operation) + ": " + cudaGetErrorString(status);
    return false;
}

Outcome<std::vector<QualifiedTypeResult>> failure(char const* message) {
    Outcome<std::vector<QualifiedTypeResult>> out;
    out.used = Device::gpu;
    out.error = message;
    return out;
}

} // namespace

Outcome<std::vector<QualifiedTypeResult>> qualified_type_queries_gpu(
    std::vector<QualifiedTypeQuery> const& queries) {
    Outcome<std::vector<QualifiedTypeResult>> out;
    out.used = Device::gpu;
    if (queries.empty()) return out;

    if (queries.size() > std::numeric_limits<std::uint32_t>::max())
        return failure("qualified type query batch is too large");

    std::vector<PackedQuery> packed;
    std::vector<std::uint64_t> qualifiers;
    packed.reserve(queries.size());
    std::size_t total = 0;
    for (auto const& q : queries) {
        if (q.source.pointer_qualifiers.size() > std::numeric_limits<std::uint32_t>::max() ||
            q.target.pointer_qualifiers.size() > std::numeric_limits<std::uint32_t>::max() ||
            total > std::numeric_limits<std::uint64_t>::max() - q.source.pointer_qualifiers.size() ||
            total + q.source.pointer_qualifiers.size() > std::numeric_limits<std::uint64_t>::max() - q.target.pointer_qualifiers.size())
            return failure("qualified type pointer depth is too large");
        PackedQuery p{};
        p.source_base = q.source.base; p.target_base = q.target.base;
        p.source_pointer_offset = static_cast<std::uint64_t>(total);
        p.source_depth = static_cast<std::uint32_t>(q.source.pointer_qualifiers.size());
        p.source_base_qualifier = static_cast<std::uint8_t>(q.source.base_qualifiers);
        p.source_reference = static_cast<std::uint8_t>(q.source.reference);
        p.source_form = static_cast<std::uint8_t>(q.source.form);
        total += q.source.pointer_qualifiers.size();
        p.target_pointer_offset = static_cast<std::uint64_t>(total);
        p.target_depth = static_cast<std::uint32_t>(q.target.pointer_qualifiers.size());
        p.target_base_qualifier = static_cast<std::uint8_t>(q.target.base_qualifiers);
        p.target_reference = static_cast<std::uint8_t>(q.target.reference);
        p.target_form = static_cast<std::uint8_t>(q.target.form);
        p.kind = static_cast<std::uint8_t>(q.kind);
        total += q.target.pointer_qualifiers.size();
        packed.push_back(p);
        for (TypeQualifier qualifier : q.source.pointer_qualifiers)
            qualifiers.push_back(static_cast<std::uint8_t>(qualifier));
        for (TypeQualifier qualifier : q.target.pointer_qualifiers)
            qualifiers.push_back(static_cast<std::uint8_t>(qualifier));
    }

    Allocation d_queries, d_qualifiers, d_results;
    if (!succeeded(cudaMalloc(&d_queries.pointer, packed.size() * sizeof(PackedQuery)), "allocate qualified queries", out.error) ||
        !succeeded(cudaMalloc(&d_results.pointer, packed.size() * sizeof(PackedResult)), "allocate qualified results", out.error) ||
        (!qualifiers.empty() && !succeeded(cudaMalloc(&d_qualifiers.pointer, qualifiers.size() * sizeof(std::uint64_t)), "allocate qualifier pack", out.error)) ||
        !succeeded(cudaMemcpy(d_queries.pointer, packed.data(), packed.size() * sizeof(PackedQuery), cudaMemcpyHostToDevice), "upload qualified queries", out.error) ||
        (!qualifiers.empty() && !succeeded(cudaMemcpy(d_qualifiers.pointer, qualifiers.data(), qualifiers.size() * sizeof(std::uint64_t), cudaMemcpyHostToDevice), "upload qualifier pack", out.error))) return out;

    const unsigned threads = 256;
    const unsigned blocks = static_cast<unsigned>(std::min<std::size_t>((packed.size() + threads - 1) / threads, 65535));
    qualified_kernel<<<blocks, threads>>>(static_cast<PackedQuery const*>(d_queries.pointer),
                                          static_cast<std::uint64_t const*>(d_qualifiers.pointer),
                                          static_cast<PackedResult*>(d_results.pointer), packed.size());
    if (!succeeded(cudaGetLastError(), "launch qualified queries", out.error)) return out;

    std::vector<PackedResult> raw(packed.size());
    if (!succeeded(cudaMemcpy(raw.data(), d_results.pointer, raw.size() * sizeof(PackedResult), cudaMemcpyDeviceToHost), "download qualified results", out.error)) return out;
    out.value.reserve(raw.size());
    for (PackedResult const& item : raw) {
        out.value.push_back(QualifiedTypeResult{static_cast<QualifiedQueryState>(item.state), item.compatible != 0});
    }
    return out;
}

Outcome<std::vector<QualifiedTypeResult>> qualified_type_queries(
    std::vector<QualifiedTypeQuery> const& queries, Device requested) {
    if (requested == Device::cpu) return qualified_type_queries_cpu(queries);
    if (requested == Device::gpu) return qualified_type_queries_gpu(queries);
    if (requested == Device::automatic) {
        if (!gpu_backend_built()) return qualified_type_queries_cpu(queries);
        auto gpu = qualified_type_queries_gpu(queries);
        if (gpu) return gpu;
        auto cpu = qualified_type_queries_cpu(queries);
        cpu.used = Device::cpu;
        return cpu;
    }
    Outcome<std::vector<QualifiedTypeResult>> out;
    out.error = "invalid device selection";
    return out;
}

} } // namespace cxc::gpu_compile
