#pragma once

#include <cstddef>
#include <cstdint>
#include "binary_codegen.hpp"

#if defined(__CUDACC__)
#define GPU_FLOAT_SQRT_CODEGEN_HD __host__ __device__
#else
#define GPU_FLOAT_SQRT_CODEGEN_HD
#endif

namespace gpu_compile {

// A one-parameter scalar floating-point square-root leaf. Width is in bits.
// x86-64 ABIs pass the input and return value in XMM0. AAPCS64 uses S0 for
// F32 and D0 for F64.
struct FloatSqrtIR {
  Target target{};
  Abi abi{};
  std::uint8_t width{32};
};

// On error, size is zero. Successful code includes the return instruction.
GPU_FLOAT_SQRT_CODEGEN_HD inline Code encode_float_sqrt(
    const FloatSqrtIR& ir) noexcept {
  Code out{Status::Ok, 0, {0}};
  const bool x86 = ir.target == Target::X86_64 &&
                   (ir.abi == Abi::SysV || ir.abi == Abi::Win64);
  const bool arm = ir.target == Target::AArch64 && ir.abi == Abi::AAPCS64;
  if (!x86 && !arm) {
    out.status = Status::UnsupportedTargetAbi;
    return out;
  }
  if (ir.width != 32 && ir.width != 64) {
    out.status = Status::UnsupportedOperation;
    return out;
  }

  if (x86) {
    // SQRTSS/SQRTSD take and return the scalar in XMM0. The prefixes select
    // the single- and double-precision forms, respectively.
    out.bytes[out.size++] = ir.width == 32 ? 0xF3 : 0xF2;
    out.bytes[out.size++] = 0x0F;
    out.bytes[out.size++] = 0x51;
    out.bytes[out.size++] = 0xC0; // ModR/M: destination XMM0, source XMM0
    out.bytes[out.size++] = 0xC3; // RET
    return out;
  }

  // AAPCS64 FSQRT S0,S0 or D0,D0, followed by RET.
  const std::uint32_t fsqrt = ir.width == 32 ? 0x1E21C000u : 0x1E61C000u;
  constexpr std::uint32_t ret = 0xD65F03C0u;
  for (unsigned i = 0; i < 4; ++i)
    out.bytes[out.size++] = static_cast<std::uint8_t>(fsqrt >> (8 * i));
  for (unsigned i = 0; i < 4; ++i)
    out.bytes[out.size++] = static_cast<std::uint8_t>(ret >> (8 * i));
  return out;
}

inline Code encode_float_sqrt_cpu(const FloatSqrtIR& ir) noexcept {
  return encode_float_sqrt(ir);
}

// Host arrays of count records. Per-record errors are reported in
// Code.status. The return status describes the CUDA batch operation.
Status encode_float_sqrt_batch_cuda(const FloatSqrtIR* records, Code* results,
                                    std::size_t count) noexcept;

} // namespace gpu_compile

#undef GPU_FLOAT_SQRT_CODEGEN_HD
