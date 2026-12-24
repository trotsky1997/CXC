#pragma once

#include "divide_codegen.hpp"

#include <cstddef>
#include <cstdint>

#if defined(__CUDACC__)
#define CXC_AARCH64_DIVREM_HD __host__ __device__
#else
#define CXC_AARCH64_DIVREM_HD
#endif

namespace gpu_compile {

// AAPCS64 integer remainder leaf. The dividend and divisor occupy W0/W1
// or X0/X1. The result is returned in W0/X0. Register 2 is caller-saved.
// The operand domain follows DivideIR: divisor must be nonzero, and signed
// minimum divided by -1 is outside the supported domain. No guards are emitted.
// Only DivideOp::Rem is accepted. Errors have size zero.
CXC_AARCH64_DIVREM_HD inline Code encode_aarch64_integer_divrem(
    const DivideIR& ir) noexcept {
  Code out{Status::Ok, 0, {0}};
  if (ir.target != Target::AArch64 || ir.abi != Abi::AAPCS64) {
    out.status = Status::UnsupportedTargetAbi;
    return out;
  }
  if ((ir.width != 32 && ir.width != 64) || ir.op != DivideOp::Rem) {
    out.status = Status::UnsupportedOperation;
    return out;
  }

  const bool wide = ir.width == 64;
  // SDIV/UDIV W2, W0, W1 or X2, X0, X1.
  const std::uint32_t divide = (wide ? 0x9ac00000u : 0x1ac00000u) |
      (ir.is_signed ? 0x00000c00u : 0x00000800u) | (1u << 16) | 2u;
  // MSUB W0, W2, W1, W0 or X0, X2, X1, X0: dividend - quotient * divisor.
  const std::uint32_t subtract = (wide ? 0x9b008000u : 0x1b008000u) |
      (1u << 16) | (2u << 5);
  const std::uint32_t words[] = {divide, subtract, 0xd65f03c0u}; // RET
  for (unsigned i = 0; i < 3; ++i)
    for (unsigned b = 0; b < 4; ++b)
      out.bytes[out.size++] = static_cast<std::uint8_t>(words[i] >> (8 * b));
  return out;
}

Code encode_aarch64_integer_divrem_cpu(const DivideIR& ir) noexcept;

// Arrays contain count elements when count is nonzero. Per-record errors are
// stored in Code. The return status describes argument or transport failures.
// An empty batch succeeds without requiring pointers or a CUDA device.
Status encode_aarch64_integer_divrem_batch_cpu(
    const DivideIR* records, Code* results, std::size_t count) noexcept;
Status encode_aarch64_integer_divrem_batch_cuda(
    const DivideIR* records, Code* results, std::size_t count) noexcept;

} // namespace gpu_compile

#undef CXC_AARCH64_DIVREM_HD
