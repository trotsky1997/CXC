#pragma once
#include "compare_codegen.hpp"

namespace cxc::gpu_compile {

#if defined(__CUDACC__)
#define CXC_SELECT_OP __host__ __device__
#else
#define CXC_SELECT_OP
#endif

// Computes predicate(a,b) ? a : alternate for arity 3, or
// predicate(a,b) ? c : d for arity 4. All arguments have the same width.
struct IntegerCompareSelectIR {
    CompareTarget target{};
    CompareAbi abi{};
    CompareOp predicate{};
    std::uint8_t width = 32;
    std::uint8_t arity = 3;
};

CXC_SELECT_OP inline CompareCode encode_integer_compare_select(const IntegerCompareSelectIR& ir) noexcept {
    CompareCode out{};
    const bool x86 = ir.target == CompareTarget::x86_64 &&
                     (ir.abi == CompareAbi::sysv || ir.abi == CompareAbi::win64);
    const bool arm = ir.target == CompareTarget::aarch64 && ir.abi == CompareAbi::aapcs64;
    if (!x86 && !arm) {
        out.status = CompareStatus::unsupported_target_abi;
        return out;
    }
    if ((ir.width != 32 && ir.width != 64) || ir.predicate > CompareOp::uge ||
        (ir.arity != 3 && ir.arity != 4) || (arm && ir.arity != 3)) {
        out.status = CompareStatus::unsupported_operation;
        return out;
    }
    const bool wide = ir.width == 64, win = ir.abi == CompareAbi::win64;
    const std::uint8_t x86_cc[] = {0x44,0x45,0x4c,0x4e,0x4f,0x4d,0x42,0x46,0x47,0x43};
    const std::uint8_t arm_cc[] = {0,1,11,13,12,10,3,9,8,2};
    if (x86) {
        // Initialize the return register with the false arm.
        if (ir.arity == 3) {
            // SysV: RDX. Win64: R8.
            if (win) out.bytes[out.size++] = wide ? 0x4c : 0x44;
            else if (wide) out.bytes[out.size++] = 0x48;
            out.bytes[out.size++] = 0x89;
            out.bytes[out.size++] = win ? 0xc0 : 0xd0;
        } else {
            // SysV: RCX. Win64: R9.
            if (win) out.bytes[out.size++] = wide ? 0x4c : 0x44;
            else if (wide) out.bytes[out.size++] = 0x48;
            out.bytes[out.size++] = 0x89;
            out.bytes[out.size++] = 0xc8;
        }
        // Compare a with b.
        if (wide) out.bytes[out.size++] = 0x48;
        out.bytes[out.size++] = 0x39;
        out.bytes[out.size++] = win ? 0xd1 : 0xf7;
        // Conditionally move the true arm into the return register.
        if (ir.arity == 4 && win) out.bytes[out.size++] = wide ? 0x49 : 0x41;
        else if (wide) out.bytes[out.size++] = 0x48;
        out.bytes[out.size++] = 0x0f;
        out.bytes[out.size++] = x86_cc[static_cast<unsigned>(ir.predicate)];
        out.bytes[out.size++] = ir.arity == 3 ? (win ? 0xc1 : 0xc7) : (win ? 0xc0 : 0xc2);
        out.bytes[out.size++] = 0xc3;
    } else {
        const std::uint32_t words[] = {
            wide ? 0xeb01001fu : 0x6b01001fu,
            (wide ? 0x9a820000u : 0x1a820000u) |
                (std::uint32_t(arm_cc[static_cast<unsigned>(ir.predicate)]) << 12),
            0xd65f03c0u
        };
        for (auto v : words)
            for (unsigned b = 0; b < 4; ++b)
                out.bytes[out.size++] = static_cast<std::uint8_t>(v >> (b * 8));
    }
    return out;
}

CompareStatus encode_integer_compare_select_batch_cuda(const IntegerCompareSelectIR*, CompareCode*, std::size_t) noexcept;
#undef CXC_SELECT_OP

} // namespace cxc::gpu_compile
