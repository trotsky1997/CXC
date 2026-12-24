#pragma once
#include "qualified_type_queries.hpp"

namespace cxc { namespace gpu_compile {

// Integration: include this header where the other GPU query APIs are declared,
// compile qualified_type_cuda.cu into the CUDA backend, and call
// qualified_type_queries(queries, requested) for cpu/gpu/automatic dispatch.
// The explicit GPU entry point reports backend failures in Outcome::error.
Outcome<std::vector<QualifiedTypeResult>> qualified_type_queries_gpu(
    std::vector<QualifiedTypeQuery> const& queries);
Outcome<std::vector<QualifiedTypeResult>> qualified_type_queries(
    std::vector<QualifiedTypeQuery> const& queries, Device requested);

} } // namespace cxc::gpu_compile
