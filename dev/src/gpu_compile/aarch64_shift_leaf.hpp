#pragma once

#include "binary_codegen.hpp"

#include <cstddef>
#include <cstdint>

#if defined(__CUDACC__)
#define CXC_AARCH64_SHIFT_HD __host__ __device__
#else
#define CXC_AARCH64_SHIFT_HD
#endif

namespace gpu_compile {

// AAPCS64 integer shifts. W0/X0 holds the value and result, W1/X1 the count.
// Shr is arithmetic right shift and UShr is logical right shift.
// The hardware masks the count to five or six bits for 32- or 64-bit values.
CXC_AARCH64_SHIFT_HD inline Code encode_aarch64_shift_leaf(const IR& ir) noexcept {
    Code out{Status::Ok, 0, {0}};
    if (ir.target != Target::AArch64 || ir.abi != Abi::AAPCS64) {
        out.status = Status::UnsupportedTargetAbi;
        return out;
    }
    if (ir.width != 32 && ir.width != 64) {
        out.status = Status::UnsupportedOperation;
        return out;
    }

    const bool wide = ir.width == 64;
    std::uint32_t instruction = 0;
    switch (ir.op) {
    case BinaryOp::Shl:  instruction = wide ? 0x9AC12000u : 0x1AC12000u; break; // LSLV
    case BinaryOp::UShr: instruction = wide ? 0x9AC12400u : 0x1AC12400u; break; // LSRV
    case BinaryOp::Shr:  instruction = wide ? 0x9AC12800u : 0x1AC12800u; break; // ASRV
    default:
        out.status = Status::UnsupportedOperation;
        return out;
    }

    constexpr std::uint32_t ret = 0xD65F03C0u;
    for (unsigned i = 0; i < 4; ++i) {
        out.bytes[i] = static_cast<std::uint8_t>(instruction >> (8 * i));
        out.bytes[4 + i] = static_cast<std::uint8_t>(ret >> (8 * i));
    }
    out.size = 8;
    return out;
}

Code encode_aarch64_shift_leaf_cpu(const IR& ir) noexcept;

// Nonempty batches require count readable IRs and count writable Codes.
// Per-record errors are reported in Code; the return value describes the batch.
Status encode_aarch64_shift_leaf_batch_cpu(const IR* records, Code* results,
                                           std::size_t count) noexcept;
Status encode_aarch64_shift_leaf_batch_cuda(const IR* records, Code* results,
                                            std::size_t count) noexcept;

} // namespace gpu_compile

#undef CXC_AARCH64_SHIFT_HD
