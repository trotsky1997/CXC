#include "aarch64_compare_four_args.hpp"

namespace cxc::gpu_compile {

CompareCode encode_aarch64_compare_four_args_cpu(const Aarch64CompareFourArgsIR& ir) noexcept {
    return encode_aarch64_compare_four_args(ir);
}

Outcome<std::vector<CompareCode>> encode_aarch64_compare_four_args_batch_cpu(
    const std::vector<Aarch64CompareFourArgsIR>& records) {
    Outcome<std::vector<CompareCode>> out;
    out.used = Device::cpu;
    out.value.reserve(records.size());
    for (const auto& record : records)
        out.value.push_back(encode_aarch64_compare_four_args_cpu(record));
    return out;
}

} // namespace cxc::gpu_compile
