#include "aarch64_integer_leaf.hpp"

namespace gpu_compile {

Code encode_aarch64_integer_leaf_cpu(const IR& ir) noexcept {
  return encode_aarch64_integer_leaf(ir);
}

Status encode_aarch64_integer_leaf_batch_cpu(const IR* records, Code* results,
                                             std::size_t count) noexcept {
  if (count == 0) return Status::Ok;
  if (!records || !results) return Status::InvalidArgument;
  for (std::size_t i = 0; i < count; ++i)
    results[i] = encode_aarch64_integer_leaf_cpu(records[i]);
  return Status::Ok;
}

} // namespace gpu_compile
