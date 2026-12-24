#pragma once

#include "aarch64_compare_select.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

#if defined(__CUDACC__)
#define CXC_AARCH64_FOUR_ARGS_HD __host__ __device__
#else
#define CXC_AARCH64_FOUR_ARGS_HD
#endif

namespace cxc::gpu_compile {

// predicate(a, b) ? c : d, with arguments in W0-W3 or X0-X3.
struct Aarch64CompareFourArgsIR {
    CompareTarget target = CompareTarget::aarch64;
    CompareAbi abi = CompareAbi::aapcs64;
    CompareOp predicate{};
    std::uint8_t width = 32;
    std::uint8_t arity = 4;
    Aarch64CompareType type = Aarch64CompareType::integer;
};

// Fixed-size encoder shared by the CPU and CUDA backends.
CXC_AARCH64_FOUR_ARGS_HD inline CompareCode encode_aarch64_compare_four_args(
    const Aarch64CompareFourArgsIR& ir) noexcept {
    CompareCode out{};
    if (ir.target != CompareTarget::aarch64 || ir.abi != CompareAbi::aapcs64) {
        out.status = CompareStatus::unsupported_target_abi;
        return out;
    }
    if ((ir.width != 32 && ir.width != 64) || ir.arity != 4 ||
        ir.type != Aarch64CompareType::integer) {
        out.status = CompareStatus::unsupported_operation;
        return out;
    }

    // A64 condition codes in CompareOp order, as in compare/select.
    const std::uint8_t conditions[] = {0, 1, 11, 13, 12, 10, 3, 9, 8, 2};
    const unsigned predicate = static_cast<unsigned>(ir.predicate);
    if (predicate >= sizeof(conditions) / sizeof(conditions[0])) {
        out.status = CompareStatus::unsupported_operation;
        return out;
    }
    const bool wide = ir.width == 64;
    const std::uint32_t cmp = wide ? 0xeb01001fu : 0x6b01001fu;
    // CSEL W0, W2, W3, cond (or the corresponding X registers).
    const std::uint32_t csel = (wide ? 0x9a830040u : 0x1a830040u) |
                               (static_cast<std::uint32_t>(conditions[predicate]) << 12);
    const std::uint32_t words[] = {cmp, csel, 0xd65f03c0u};
    for (unsigned i = 0; i < 3; ++i)
        for (unsigned b = 0; b < 4; ++b)
            out.bytes[out.size++] = static_cast<std::uint8_t>(words[i] >> (8 * b));
    return out;
}

CompareCode encode_aarch64_compare_four_args_cpu(const Aarch64CompareFourArgsIR&) noexcept;
// Individual unsupported records are reported in their CompareCode status.
Outcome<std::vector<CompareCode>> encode_aarch64_compare_four_args_batch_cpu(
    const std::vector<Aarch64CompareFourArgsIR>& records);
Outcome<std::vector<CompareCode>> encode_aarch64_compare_four_args_batch_cuda(
    const std::vector<Aarch64CompareFourArgsIR>& records);

} // namespace cxc::gpu_compile

#undef CXC_AARCH64_FOUR_ARGS_HD
