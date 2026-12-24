#pragma once

#include <cstddef>
#include <cstdint>
#include "binary_codegen.hpp"

#if defined(__CUDACC__)
#define GPU_FLOAT_CODEGEN_HD __host__ __device__
#else
#define GPU_FLOAT_CODEGEN_HD
#endif

namespace gpu_compile {

enum class FloatOp : std::uint8_t { Add, Sub, Mul, Div };

// A two-parameter scalar floating-point leaf. Width is in bits.
// Both supported x86-64 ABIs pass the operands in XMM0 and XMM1.
// AAPCS64 uses S0/S1 for f32 and D0/D1 for f64.
struct FloatIR {
  Target target{};
  Abi abi{};
  FloatOp op{};
  std::uint8_t width{32};
};

// Use the shared Code and Status types for integration with leaf codegen.
// On error, size is zero. Successful code includes the return instruction.
GPU_FLOAT_CODEGEN_HD inline Code encode_float(const FloatIR& ir) noexcept {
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

  std::uint8_t opcode = 0;
  std::uint32_t arm_word = 0;
  switch (ir.op) {
    case FloatOp::Add: opcode = 0x58; arm_word = 0x1E212800u; break;
    case FloatOp::Sub: opcode = 0x5C; arm_word = 0x1E213800u; break;
    case FloatOp::Mul: opcode = 0x59; arm_word = 0x1E210800u; break;
    case FloatOp::Div: opcode = 0x5E; arm_word = 0x1E211800u; break;
    default:
      out.status = Status::UnsupportedOperation;
      return out;
  }

  if (x86) {
    // ADDSS/ADDSD, SUBSS/SUBSD, MULSS/MULSD, DIVSS/DIVSD.
    // ModR/M selects XMM0 as destination and XMM1 as source.
    out.bytes[out.size++] = ir.width == 32 ? 0xF3 : 0xF2;
    out.bytes[out.size++] = 0x0F;
    out.bytes[out.size++] = opcode;
    out.bytes[out.size++] = 0xC1;
    out.bytes[out.size++] = 0xC3;
    return out;
  }

  // AArch64 scalar FP instructions use Rd=0, Rn=0, Rm=1.
  // Bit 22 selects double precision. Emit little-endian instructions.
  if (ir.width == 64) arm_word |= 0x00400000u;
  constexpr std::uint32_t ret = 0xD65F03C0u;
  for (unsigned i = 0; i < 4; ++i)
    out.bytes[out.size++] = static_cast<std::uint8_t>(arm_word >> (8 * i));
  for (unsigned i = 0; i < 4; ++i)
    out.bytes[out.size++] = static_cast<std::uint8_t>(ret >> (8 * i));
  return out;
}

inline Code encode_float_cpu(const FloatIR& ir) noexcept {
  return encode_float(ir);
}

// Host arrays of count records. Per-record errors are reported in Code.status.
// The return status describes the CUDA batch operation.
Status encode_float_batch_cuda(const FloatIR* records, Code* results,
                               std::size_t count) noexcept;

} // namespace gpu_compile

#undef GPU_FLOAT_CODEGEN_HD
