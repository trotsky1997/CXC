#include "aarch64_shift_leaf.hpp"

#include <limits>

namespace gpu_compile {

Code encode_aarch64_shift_leaf_cpu(const IR& ir) noexcept {
    return encode_aarch64_shift_leaf(ir);
}

Status encode_aarch64_shift_leaf_batch_cpu(const IR* records, Code* results,
                                           std::size_t count) noexcept {
    if (!count) return Status::Ok;
    if (!records || !results ||
        count > (std::numeric_limits<std::size_t>::max)() / sizeof(IR) ||
        count > (std::numeric_limits<std::size_t>::max)() / sizeof(Code))
        return Status::InvalidArgument;

    for (std::size_t i = 0; i < count; ++i)
        results[i] = encode_aarch64_shift_leaf(records[i]);
    return Status::Ok;
}

} // namespace gpu_compile

#ifndef CXC_GPU_CUDA
namespace gpu_compile {
Status encode_aarch64_shift_leaf_batch_cuda(const IR* records,Code* results,std::size_t count) noexcept {
    if(!count)return Status::Ok;
    if(!records || !results ||
       count>(std::numeric_limits<std::size_t>::max)()/sizeof(IR) ||
       count>(std::numeric_limits<std::size_t>::max)()/sizeof(Code))
        return Status::InvalidArgument;
    return Status::CudaFailure;
}
}
#endif
