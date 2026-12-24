#pragma once

#include "binary_codegen.hpp"

#include <cstddef>
#include <cstdint>

#if defined(__CUDACC__)
#define GPU_DIVIDE_CODEGEN_HD __host__ __device__
#else
#define GPU_DIVIDE_CODEGEN_HD
#endif

namespace gpu_compile {

enum class DivideOp : std::uint8_t { Div, Rem };

// Both arguments are direct integer scalars of the same width and signedness.
// Argument 0 is the dividend and argument 1 is the divisor.
// Generated code requires a nonzero divisor. For signed operations, the
// minimum signed value divided by -1 is outside the supported operand domain.
// Signed division truncates toward zero and remainder has the dividend's sign.
struct DivideIR {
  Target target = Target::X86_64;
  Abi abi = Abi::SysV;
  DivideOp op = DivideOp::Div;
  std::uint8_t width = 32;
  bool is_signed = true;
};

// On error, size is zero. Successful code includes the return instruction.
// The shared Code type has room for the longest emitted sequence (16 bytes).
GPU_DIVIDE_CODEGEN_HD inline Code encode_divide(const DivideIR& ir) noexcept {
  Code out{Status::Ok, 0, {0}};
  const bool x86 = ir.target == Target::X86_64 &&
                   (ir.abi == Abi::SysV || ir.abi == Abi::Win64);
  const bool arm = ir.target == Target::AArch64 && ir.abi == Abi::AAPCS64;
  if (!x86 && !arm) {
    out.status = Status::UnsupportedTargetAbi;
    return out;
  }
  if ((ir.width != 32 && ir.width != 64) ||
      (ir.op != DivideOp::Div && ir.op != DivideOp::Rem)) {
    out.status = Status::UnsupportedOperation;
    return out;
  }

  const bool wide = ir.width == 64;
  const bool remainder = ir.op == DivideOp::Rem;
  if (x86) {
    const bool win = ir.abi == Abi::Win64;
    if (win) {
      // RDX holds argument 1 and is also the high dividend register.
      // Save the divisor in caller-saved R10 before preparing RDX.
      out.bytes[out.size++] = 0x49;
      out.bytes[out.size++] = 0x89;
      out.bytes[out.size++] = 0xD2; // mov r10, rdx
    }
    if (wide) out.bytes[out.size++] = 0x48;
    out.bytes[out.size++] = 0x89;
    out.bytes[out.size++] = win ? 0xC8 : 0xF8; // mov [r]ax, [rcx/rdi]

    // Prepare EDX:EAX or RDX:RAX. CDQ/CQO sign-extend the low half.
    if (ir.is_signed) {
      if (wide) out.bytes[out.size++] = 0x48;
      out.bytes[out.size++] = 0x99;
    } else {
      out.bytes[out.size++] = 0x31;
      out.bytes[out.size++] = 0xD2; // xor edx, edx
    }

    // IDIV /7 or DIV /6, using [r]si on SysV and [r]10 on Win64.
    if (wide || win)
      out.bytes[out.size++] = static_cast<std::uint8_t>(
          0x40u | (wide ? 8u : 0u) | (win ? 1u : 0u));
    out.bytes[out.size++] = 0xF7;
    out.bytes[out.size++] = static_cast<std::uint8_t>(
        (ir.is_signed ? 0xF8u : 0xF0u) | (win ? 2u : 6u));
    if (remainder) {
      if (wide) out.bytes[out.size++] = 0x48;
      out.bytes[out.size++] = 0x89;
      out.bytes[out.size++] = 0xD0; // mov [r]ax, [r]dx
    }
    out.bytes[out.size++] = 0xC3;
    return out;
  }

  // AAPCS64 passes the operands in W0/W1 or X0/X1. For remainder,
  // keep the original dividend in register 0 and place the quotient in
  // caller-saved register 2. MSUB then computes dividend - quotient*divisor.
  const std::uint32_t div = (wide ? 0x9AC00000u : 0x1AC00000u) |
                            (ir.is_signed ? 0x00000C00u : 0x00000800u) |
                            (1u << 16) | (remainder ? 2u : 0u);
  const std::uint32_t msub = (wide ? 0x9B008000u : 0x1B008000u) |
                             (1u << 16) | (2u << 5);
  const std::uint32_t words[3] = {div, msub, 0xD65F03C0u};
  for (unsigned i = 0; i < 3; ++i) {
    if (i == 1 && !remainder) continue;
    for (unsigned b = 0; b < 4; ++b)
      out.bytes[out.size++] = static_cast<std::uint8_t>(words[i] >> (8 * b));
  }
  return out;
}

inline Code encode_divide_cpu(const DivideIR& ir) noexcept {
  return encode_divide(ir);
}

// Host arrays of count records. Return value describes batch transport;
// each result carries its own encoding status. An empty batch succeeds
// without requiring nonnull pointers or a CUDA device.
Status encode_divide_batch_cuda(const DivideIR* records, Code* results,
                                std::size_t count) noexcept;

} // namespace gpu_compile

#undef GPU_DIVIDE_CODEGEN_HD
