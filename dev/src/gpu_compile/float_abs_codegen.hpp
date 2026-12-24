#pragma once

#include <cstddef>
#include <cstdint>
#include "binary_codegen.hpp"

#if defined(__CUDACC__)
#define GPU_FLOAT_ABS_CODEGEN_HD __host__ __device__
#else
#define GPU_FLOAT_ABS_CODEGEN_HD
#endif

namespace gpu_compile {

// Scalar absolute-value leaf. Width is in bits. The input and result use
// XMM0 on x86-64 and S0/D0 on AAPCS64.
struct FloatAbsIR {
  Target target{};
  Abi abi{};
  std::uint8_t width{32};
};

// Successful code includes RET. Errors leave size zero.
GPU_FLOAT_ABS_CODEGEN_HD inline Code encode_float_abs(
    const FloatAbsIR& ir) noexcept {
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

  const bool wide = ir.width == 64;
  if (x86) {
    // MOVD/MOVQ EAX/RAX, XMM0. These instructions require SSE2, which
    // is part of the x86-64 baseline.
    out.bytes[out.size++] = 0x66;
    if (wide) out.bytes[out.size++] = 0x48;
    out.bytes[out.size++] = 0x0F;
    out.bytes[out.size++] = 0x7E;
    out.bytes[out.size++] = 0xC0;

    // BTR EAX/RAX, 31/63 clears only the sign bit of the integer mask.
    if (wide) out.bytes[out.size++] = 0x48;
    out.bytes[out.size++] = 0x0F;
    out.bytes[out.size++] = 0xBA;
    out.bytes[out.size++] = 0xF0;
    out.bytes[out.size++] = wide ? 63 : 31;

    // MOVD/MOVQ XMM0, EAX/RAX; RET.
    out.bytes[out.size++] = 0x66;
    if (wide) out.bytes[out.size++] = 0x48;
    out.bytes[out.size++] = 0x0F;
    out.bytes[out.size++] = 0x6E;
    out.bytes[out.size++] = 0xC0;
    out.bytes[out.size++] = 0xC3;
    return out;
  }

  // FABS S0, S0 / FABS D0, D0 followed by RET, little endian.
  const std::uint32_t word = wide ? 0x1E60C000u : 0x1E20C000u;
  constexpr std::uint32_t ret = 0xD65F03C0u;
  for (unsigned i = 0; i < 4; ++i)
    out.bytes[out.size++] = static_cast<std::uint8_t>(word >> (8 * i));
  for (unsigned i = 0; i < 4; ++i)
    out.bytes[out.size++] = static_cast<std::uint8_t>(ret >> (8 * i));
  return out;
}

inline Code encode_float_abs_cpu(const FloatAbsIR& ir) noexcept {
  return encode_float_abs(ir);
}

// Host arrays of count records. Per-record errors are in Code.status.
// The return status describes the CUDA batch operation.
Status encode_float_abs_batch_cuda(const FloatAbsIR* records, Code* results,
                                   std::size_t count) noexcept;

} // namespace gpu_compile

#undef GPU_FLOAT_ABS_CODEGEN_HD
