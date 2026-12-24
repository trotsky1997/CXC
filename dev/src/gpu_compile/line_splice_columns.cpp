#include "line_splice_columns.hpp"

namespace cxc { namespace gpu_compile {

Outcome<LineSpliceColumns> line_splice_columns_cpu(const std::string& source) {
    Outcome<LineSpliceColumns> result;
    result.used = Device::cpu;
    result.value.flags.resize(source.size());
    for (std::size_t i = 0; i < source.size(); ++i)
        result.value.flags[i] = line_splice_detail::classify_byte(source.data(), source.size(), i);
    return result;
}

#ifndef CXC_GPU_CUDA
Outcome<LineSpliceColumns> line_splice_columns_gpu(const std::string&) {
    Outcome<LineSpliceColumns> result;
    result.used = Device::gpu;
    result.error = "CUDA line splice backend is unavailable";
    return result;
}
#endif

Outcome<LineSpliceColumns> line_splice_columns(const std::string& source, Device requested) {
    if (requested == Device::cpu) return line_splice_columns_cpu(source);
    if (requested == Device::gpu) return line_splice_columns_gpu(source);
    auto result = line_splice_columns_gpu(source);
    if (result) return result;
    return line_splice_columns_cpu(source);
}

} } // namespace cxc::gpu_compile
