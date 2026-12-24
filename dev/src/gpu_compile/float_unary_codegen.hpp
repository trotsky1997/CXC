#pragma once

#include <cstddef>
#include <cstdint>
#include "binary_codegen.hpp"

#if defined(__CUDACC__)
#define GPU_FLOAT_UNARY_CODEGEN_HD __host__ __device__
#else
#define GPU_FLOAT_UNARY_CODEGEN_HD
#endif

namespace gpu_compile {

enum class FloatUnaryOp : std::uint8_t { Negate, Absolute };

// A one-parameter scalar floating-point leaf. Width is in bits.
// x86-64 ABIs pass the input and return value in XMM0. AAPCS64 uses
// S0 for F32 and D0 for F64.
struct FloatUnaryIR {
  Target target{};
  Abi abi{};
  FloatUnaryOp op{};
  std::uint8_t width{32};
};

// On error, size is zero. Successful code includes the return instruction.
GPU_FLOAT_UNARY_CODEGEN_HD inline Code encode_float_unary(
    const FloatUnaryIR& ir) noexcept {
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
  if (ir.op != FloatUnaryOp::Negate && ir.op != FloatUnaryOp::Absolute) {
    out.status = Status::UnsupportedOperation;
    return out;
  }

  if (x86) {
    // Move the scalar bit pattern through the integer return register.
    const bool wide=ir.width==64;
    out.bytes[out.size++]=0x66;
    if(wide)out.bytes[out.size++]=0x48;
    out.bytes[out.size++]=0x0F;out.bytes[out.size++]=0x7E;out.bytes[out.size++]=0xC0;
    if(wide)out.bytes[out.size++]=0x48;
    out.bytes[out.size++]=0x0F;out.bytes[out.size++]=0xBA;
    out.bytes[out.size++]=ir.op==FloatUnaryOp::Negate?0xF8:0xF0;
    out.bytes[out.size++]=wide?63:31;
    out.bytes[out.size++]=0x66;
    if(wide)out.bytes[out.size++]=0x48;
    out.bytes[out.size++]=0x0F;out.bytes[out.size++]=0x6E;out.bytes[out.size++]=0xC0;
    out.bytes[out.size++]=0xC3;
    return out;
  }

  // AArch64 scalar FNEG/FABS use Rd=Rn=0. Bit 22 selects double precision.
  std::uint32_t word = ir.op == FloatUnaryOp::Negate ? 0x1E214000u : 0x1E20C000u;
  if (ir.width == 64) word |= 0x00400000u;
  constexpr std::uint32_t ret = 0xD65F03C0u;
  for (unsigned i = 0; i < 4; ++i)
    out.bytes[out.size++] = static_cast<std::uint8_t>(word >> (8 * i));
  for (unsigned i = 0; i < 4; ++i)
    out.bytes[out.size++] = static_cast<std::uint8_t>(ret >> (8 * i));
  return out;
}

inline Code encode_float_unary_cpu(const FloatUnaryIR& ir) noexcept {
  return encode_float_unary(ir);
}

// Host arrays of count records. Per-record errors are reported in Code.status.
// The return status describes the CUDA batch operation.
Status encode_float_unary_batch_cuda(const FloatUnaryIR* records, Code* results,
                                     std::size_t count) noexcept;

} // namespace gpu_compile

#undef GPU_FLOAT_UNARY_CODEGEN_HD
