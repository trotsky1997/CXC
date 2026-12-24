#pragma once

#include <cstddef>
#include <cstdint>
#include "binary_codegen.hpp"

#if defined(__CUDACC__)
#define GPU_FMA_CODEGEN_HD __host__ __device__
#else
#define GPU_FMA_CODEGEN_HD
#endif

namespace gpu_compile {

enum class FmaIsa : std::uint8_t {
  FMA3,
  AArch64ScalarFMADD
};

// A three-parameter fused multiply-add leaf. The ISA is explicit so callers
// cannot accidentally emit an instruction their execution target lacks.
// x86-64 SysV and Win64 pass values in XMM0, XMM1, and XMM2; AAPCS64 uses
// S0/S1/S2 or D0/D1/D2. The result is returned in the first register.
struct FmaIR {
  Target target{};
  Abi abi{};
  FmaIsa isa{};
  std::uint8_t width{32};
};

// On error, size is zero. Successful code includes the return instruction.
GPU_FMA_CODEGEN_HD inline Code encode_fma(const FmaIR& ir) noexcept {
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
    if (ir.isa != FmaIsa::FMA3) {
      out.status = Status::UnsupportedOperation;
      return out;
    }
    // VFMADD213SS/SD xmm0,xmm1,xmm2 computes xmm1*xmm0+xmm2.
    // VEX.L=0, destination XMM0, vvvv=XMM1, r/m=XMM2.
    out.bytes[out.size++] = 0xC4;
    out.bytes[out.size++] = 0xE2;
    out.bytes[out.size++] = ir.width == 32 ? 0x71 : 0xF1;
    out.bytes[out.size++] = 0xA9;
    out.bytes[out.size++] = 0xC2;
    out.bytes[out.size++] = 0xC3;
    return out;
  }

  if (ir.isa != FmaIsa::AArch64ScalarFMADD) {
    out.status = Status::UnsupportedOperation;
    return out;
  }
  // FMADD S0,S0,S1,S2 or D0,D0,D1,D2, then RET.
  std::uint32_t fmadd = 0x1F010800u;
  if (ir.width == 64) fmadd |= 0x00400000u;
  constexpr std::uint32_t ret = 0xD65F03C0u;
  for (unsigned i = 0; i < 4; ++i)
    out.bytes[out.size++] = static_cast<std::uint8_t>(fmadd >> (8 * i));
  for (unsigned i = 0; i < 4; ++i)
    out.bytes[out.size++] = static_cast<std::uint8_t>(ret >> (8 * i));
  return out;
}

inline Code encode_fma_cpu(const FmaIR& ir) noexcept {
  return encode_fma(ir);
}

// Host arrays of count records. Per-record errors are reported in Code.status.
// The return status describes the CUDA batch operation.
Status encode_fma_batch_cuda(const FmaIR* records, Code* results,
                             std::size_t count) noexcept;

} // namespace gpu_compile

#undef GPU_FMA_CODEGEN_HD
