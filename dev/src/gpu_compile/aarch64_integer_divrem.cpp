#include "aarch64_integer_divrem.hpp"

#include <limits>

namespace gpu_compile {

Code encode_aarch64_integer_divrem_cpu(const DivideIR& ir) noexcept {
  return encode_aarch64_integer_divrem(ir);
}

Status encode_aarch64_integer_divrem_batch_cpu(
    const DivideIR* records, Code* results, std::size_t count) noexcept {
  if (count == 0) return Status::Ok;
  if (!records || !results ||
      count > (std::numeric_limits<std::size_t>::max)() / sizeof(DivideIR) ||
      count > (std::numeric_limits<std::size_t>::max)() / sizeof(Code))
    return Status::InvalidArgument;
  for (std::size_t i = 0; i < count; ++i)
    results[i] = encode_aarch64_integer_divrem(records[i]);
  return Status::Ok;
}

} // namespace gpu_compile

#ifndef CXC_GPU_CUDA
namespace gpu_compile {
Status encode_aarch64_integer_divrem_batch_cuda(const DivideIR* records,Code* results,std::size_t count) noexcept {
    if(!count)return Status::Ok;
    if(!records || !results ||
       count>(std::numeric_limits<std::size_t>::max)()/sizeof(DivideIR) ||
       count>(std::numeric_limits<std::size_t>::max)()/sizeof(Code))
        return Status::InvalidArgument;
    return Status::CudaFailure;
}
}
#endif
