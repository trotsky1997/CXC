#include "aarch64_compare_select.hpp"

namespace cxc::gpu_compile {

CompareCode encode_aarch64_compare_select_cpu(const Aarch64CompareSelectIR& ir) noexcept {
    return encode_aarch64_compare_select(ir);
}

Outcome<std::vector<CompareCode>> encode_aarch64_compare_select_batch_cpu(
    const std::vector<Aarch64CompareSelectIR>& records) {
    Outcome<std::vector<CompareCode>> out;
    out.used = Device::cpu;
    out.value.reserve(records.size());
    for (const auto& record : records)
        out.value.push_back(encode_aarch64_compare_select_cpu(record));
    return out;
}

} // namespace cxc::gpu_compile
