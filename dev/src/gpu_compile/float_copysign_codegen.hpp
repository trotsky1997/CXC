#pragma once

#include <cstddef>
#include <cstdint>
#include "binary_codegen.hpp"

#if defined(__CUDACC__)
#define GPU_FLOAT_COPYSIGN_CODEGEN_HD __host__ __device__
#else
#define GPU_FLOAT_COPYSIGN_CODEGEN_HD
#endif

namespace gpu_compile {

// Scalar copysign(magnitude, sign). Width is in bits.
// x86-64 uses XMM0 and XMM1, returning XMM0.
// AAPCS64 uses S0/S1 or D0/D1, returning S0 or D0.
struct FloatCopysignIR {
  Target target{};
  Abi abi{};
  std::uint8_t width{32};
};

struct FloatCopysignCode { Status status; std::uint8_t size; std::uint8_t bytes[40]; };

// Successful code includes RET. Errors leave size zero.
// All operations on the floating-point representations are bitwise.
GPU_FLOAT_COPYSIGN_CODEGEN_HD inline FloatCopysignCode encode_float_copysign(
    const FloatCopysignIR& ir) noexcept {
  FloatCopysignCode out{Status::Ok, 0, {0}};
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
    // MOVD/MOVQ EAX/RAX, XMM0; MOVD/MOVQ EDX/RDX, XMM1.
    // Both integer registers are caller-saved on SysV and Win64.
    out.bytes[out.size++] = 0x66;
    if (wide) out.bytes[out.size++] = 0x48;
    out.bytes[out.size++] = 0x0F;
    out.bytes[out.size++] = 0x7E;
    out.bytes[out.size++] = 0xC0;
    out.bytes[out.size++] = 0x66;
    if (wide) out.bytes[out.size++] = 0x48;
    out.bytes[out.size++] = 0x0F;
    out.bytes[out.size++] = 0x7E;
    out.bytes[out.size++] = 0xCA;

    // BTR EAX/RAX, 31/63 clears the magnitude sign bit.
    if (wide) out.bytes[out.size++] = 0x48;
    out.bytes[out.size++] = 0x0F;
    out.bytes[out.size++] = 0xBA;
    out.bytes[out.size++] = 0xF0;
    out.bytes[out.size++] = wide ? 63 : 31;

    // SHR EDX/RDX, 31/63; SHL EDX/RDX, 31/63 isolates the sign.
    if (wide) out.bytes[out.size++] = 0x48;
    out.bytes[out.size++] = 0xC1;
    out.bytes[out.size++] = 0xEA;
    out.bytes[out.size++] = wide ? 63 : 31;
    if (wide) out.bytes[out.size++] = 0x48;
    out.bytes[out.size++] = 0xC1;
    out.bytes[out.size++] = 0xE2;
    out.bytes[out.size++] = wide ? 63 : 31;

    // OR EAX/RAX, EDX/RDX; MOVD/MOVQ XMM0, EAX/RAX; RET.
    if (wide) out.bytes[out.size++] = 0x48;
    out.bytes[out.size++] = 0x09;
    out.bytes[out.size++] = 0xD0;
    out.bytes[out.size++] = 0x66;
    if (wide) out.bytes[out.size++] = 0x48;
    out.bytes[out.size++] = 0x0F;
    out.bytes[out.size++] = 0x6E;
    out.bytes[out.size++] = 0xC0;
    out.bytes[out.size++] = 0xC3;
    return out;
  }

  // FMOV W0,S0 / X0,D0; FMOV W1,S1 / X1,D1.
  // BFI W0,W1,#31,#1 / X0,X1,#63,#1 inserts the sign bit.
  // FMOV S0,W0 / D0,X0; RET. Emit little-endian instructions.
  const std::uint32_t words[6] = {
      wide ? 0x9E660000u : 0x1E260000u,
      wide ? 0x9E660021u : 0x1E260021u,
      wide ? 0xD37FFC21u : 0x531F7C21u,
      wide ? 0xB3410020u : 0x33010020u,
      wide ? 0x9E670000u : 0x1E270000u,
      0xD65F03C0u};
  for (unsigned j = 0; j < 6; ++j) {
    for (unsigned i = 0; i < 4; ++i)
      out.bytes[out.size++] = static_cast<std::uint8_t>(words[j] >> (8 * i));
  }
  return out;
}

inline FloatCopysignCode encode_float_copysign_cpu(const FloatCopysignIR& ir) noexcept {
  return encode_float_copysign(ir);
}

// Host arrays of count records. Per-record errors are in FloatCopysignCode.status.
// The return status describes the CUDA batch operation.
Status encode_float_copysign_batch_cuda(const FloatCopysignIR* records,
                                        FloatCopysignCode* results,
                                        std::size_t count) noexcept;

} // namespace gpu_compile

#undef GPU_FLOAT_COPYSIGN_CODEGEN_HD
