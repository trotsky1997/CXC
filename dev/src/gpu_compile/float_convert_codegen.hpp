#pragma once

#include "binary_codegen.hpp"

#include <cstddef>
#include <cstdint>

#if defined(__CUDACC__)
#define GPU_FLOAT_CONVERT_CODEGEN_HD __host__ __device__
#else
#define GPU_FLOAT_CONVERT_CODEGEN_HD
#endif

namespace gpu_compile {

enum class FloatConvertOp : std::uint8_t {
  F32ToF64,
  F64ToF32,
  I32ToF32,
  I32ToF64,
  I64ToF32,
  I64ToF64
};

// A direct scalar conversion leaf with one argument in the platform ABI's
// first integer or floating-point argument register.
struct FloatConvertIR {
  Target target{};
  Abi abi{};
  FloatConvertOp op{};
};

// The largest emitted sequence is eight bytes on AArch64. Use the shared Code
// and Status types used by the other leaf encoders.
GPU_FLOAT_CONVERT_CODEGEN_HD inline Code encode_float_convert(
    const FloatConvertIR& ir) noexcept {
  Code out{Status::Ok, 0, {0}};
  const bool x86 = ir.target == Target::X86_64 &&
                   (ir.abi == Abi::SysV || ir.abi == Abi::Win64);
  const bool arm = ir.target == Target::AArch64 && ir.abi == Abi::AAPCS64;
  if (!x86 && !arm) {
    out.status = Status::UnsupportedTargetAbi;
    return out;
  }

  if (ir.op != FloatConvertOp::F32ToF64 &&
      ir.op != FloatConvertOp::F64ToF32 &&
      ir.op != FloatConvertOp::I32ToF32 &&
      ir.op != FloatConvertOp::I32ToF64 &&
      ir.op != FloatConvertOp::I64ToF32 &&
      ir.op != FloatConvertOp::I64ToF64) {
    out.status = Status::UnsupportedOperation;
    return out;
  }

  const bool fp_input = ir.op == FloatConvertOp::F32ToF64 ||
                        ir.op == FloatConvertOp::F64ToF32;
  const bool source64 = ir.op == FloatConvertOp::F64ToF32 ||
                        ir.op == FloatConvertOp::I64ToF32 ||
                        ir.op == FloatConvertOp::I64ToF64;
  const bool dest64 = ir.op == FloatConvertOp::F32ToF64 ||
                      ir.op == FloatConvertOp::I32ToF64 ||
                      ir.op == FloatConvertOp::I64ToF64;

  if (x86) {
    // CVTSS2SD/CVTSD2SS convert XMM0 in place. Integer arguments arrive in
    // EDI/RSI... on SysV or ECX/RDX... on Win64; arg0 is EDI or ECX.
    if (fp_input) {
      out.bytes[out.size++] = source64 ? 0xF2 : 0xF3;
      out.bytes[out.size++] = 0x0F;
      out.bytes[out.size++] = 0x5A;
      out.bytes[out.size++] = 0xC0; // XMM0, XMM0
    } else {
      out.bytes[out.size++] = dest64 ? 0xF2 : 0xF3; // CVTSI2SD / CVTSI2SS
      if (source64) out.bytes[out.size++] = 0x48; // REX.W selects r/m64
      out.bytes[out.size++] = 0x0F;
      out.bytes[out.size++] = 0x2A;
      out.bytes[out.size++] = ir.abi == Abi::SysV ? 0xC7 : 0xC1;
    }
    out.bytes[out.size++] = 0xC3;
    return out;
  }

  // AAPCS64 uses S0/D0 for FP inputs and results, W0/X0 for integer inputs.
  // SCVTF selects integer source width with bit 31 and FP result width with
  // bit 22. FCVT uses the corresponding scalar FP precision encoding.
  std::uint32_t word = 0;
  if (fp_input) {
    word = ir.op == FloatConvertOp::F32ToF64 ? 0x1E22C000u : 0x1E624000u;
  } else {
    word = 0x1E220000u;
    if (source64) word |= 0x80000000u;
    if (dest64) word |= 0x00400000u;
  }
  constexpr std::uint32_t ret = 0xD65F03C0u;
  for (unsigned i = 0; i < 4; ++i)
    out.bytes[out.size++] = static_cast<std::uint8_t>(word >> (8 * i));
  for (unsigned i = 0; i < 4; ++i)
    out.bytes[out.size++] = static_cast<std::uint8_t>(ret >> (8 * i));
  return out;
}

inline Code encode_float_convert_cpu(const FloatConvertIR& ir) noexcept {
  return encode_float_convert(ir);
}

// The return value describes CUDA batch transport/execution. Each output
// contains the status and bytes for its corresponding input record.
Status encode_float_convert_batch_cuda(const FloatConvertIR* records,
                                       Code* results,
                                       std::size_t count) noexcept;

} // namespace gpu_compile

#undef GPU_FLOAT_CONVERT_CODEGEN_HD
