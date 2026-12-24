#include "source_line_index.hpp"
#include "punctuator_columns.hpp"
#include "scope_name_queries.hpp"

#ifndef CXC_GPU_CUDA
namespace cxc { namespace gpu_compile {
Outcome<SourceLineIndex> source_line_index_gpu(const std::string&) {
    Outcome<SourceLineIndex> result; result.used = Device::gpu;
    result.error = "CUDA source line stage unavailable in this build"; return result;
}
Outcome<std::vector<PunctuatorCandidate>> punctuator_columns_gpu(const std::string&) {
    Outcome<std::vector<PunctuatorCandidate>> result; result.used = Device::gpu;
    result.error = "CUDA punctuator stage unavailable in this build"; return result;
}
Outcome<ScopeNameBatch> scope_name_queries_gpu(const ScopeColumns&,
    const std::vector<LookupQuery>&, std::size_t) {
    Outcome<ScopeNameBatch> result; result.used = Device::gpu;
    result.error = "CUDA scope name stage unavailable in this build"; return result;
}
} }
#endif
