#pragma once

#include "integer_compare_select_codegen.hpp"
#include "stages.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

#if defined(__CUDACC__)
#define CXC_AARCH64_SELECT_HD __host__ __device__
#else
#define CXC_AARCH64_SELECT_HD
#endif

namespace cxc::gpu_compile {

enum class Aarch64CompareResult : std::uint8_t { select, boolean };
enum class Aarch64CompareType : std::uint8_t { integer, floating };

// select: predicate(a, b) ? a : alternate, in registers 0, 1, 2.
// boolean: predicate(a, b), returning 0 or 1 in W0.
// All arguments have the specified integer width. Signedness is in predicate.
struct Aarch64CompareSelectIR {
    CompareTarget target = CompareTarget::aarch64;
    CompareAbi abi = CompareAbi::aapcs64;
    CompareOp predicate{};
    std::uint8_t width = 32;
    std::uint8_t arity = 3;
    Aarch64CompareResult result = Aarch64CompareResult::select;
    Aarch64CompareType type = Aarch64CompareType::integer;
};

// Fixed-size, allocation-free encoder shared by host and device.
CXC_AARCH64_SELECT_HD inline CompareCode encode_aarch64_compare_select(
    const Aarch64CompareSelectIR& ir) noexcept {
    CompareCode out{};
    if (ir.target != CompareTarget::aarch64 || ir.abi != CompareAbi::aapcs64) {
        out.status = CompareStatus::unsupported_target_abi;
        return out;
    }
    if ((ir.width != 32 && ir.width != 64) ||
        ir.type != Aarch64CompareType::integer ||
        (ir.result != Aarch64CompareResult::select && ir.result != Aarch64CompareResult::boolean) ||
        (ir.result == Aarch64CompareResult::select ? ir.arity != 3 : ir.arity != 2)) {
        out.status = CompareStatus::unsupported_operation;
        return out;
    }
    // A64 conditions in CompareOp order, matching integer_compare_select_codegen.
    const std::uint8_t conditions[] = {0, 1, 11, 13, 12, 10, 3, 9, 8, 2};
    const unsigned predicate = static_cast<unsigned>(ir.predicate);
    if (predicate >= sizeof(conditions) / sizeof(conditions[0])) {
        out.status = CompareStatus::unsupported_operation;
        return out;
    }
    const std::uint32_t condition = conditions[predicate];
    const bool wide = ir.width == 64;
    const std::uint32_t cmp = wide ? 0xeb01001fu : 0x6b01001fu;
    const std::uint32_t select = ir.result == Aarch64CompareResult::select
        ? ((wide ? 0x9a820000u : 0x1a820000u) | (condition << 12))
        // CSET W0, condition is CSINC W0, WZR, WZR, inverse condition.
        : (0x1a9f07e0u | ((condition ^ 1u) << 12));
    const std::uint32_t words[] = {cmp, select, 0xd65f03c0u};
    for (unsigned i = 0; i < 3; ++i)
        for (unsigned b = 0; b < 4; ++b)
            out.bytes[out.size++] = static_cast<std::uint8_t>(words[i] >> (8 * b));
    return out;
}

CompareCode encode_aarch64_compare_select_cpu(const Aarch64CompareSelectIR&) noexcept;
// A successful stage can contain individual unsupported records in its value.
Outcome<std::vector<CompareCode>> encode_aarch64_compare_select_batch_cpu(
    const std::vector<Aarch64CompareSelectIR>& records);
Outcome<std::vector<CompareCode>> encode_aarch64_compare_select_batch_cuda(
    const std::vector<Aarch64CompareSelectIR>& records);

} // namespace cxc::gpu_compile

#undef CXC_AARCH64_SELECT_HD
