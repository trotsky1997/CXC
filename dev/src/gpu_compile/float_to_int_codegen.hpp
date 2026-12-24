#pragma once

#include "binary_codegen.hpp"

#include <cstddef>
#include <cstdint>

#if defined(__CUDACC__)
#define GPU_FLOAT_TO_INT_CODEGEN_HD __host__ __device__
#else
#define GPU_FLOAT_TO_INT_CODEGEN_HD
#endif

namespace gpu_compile {

enum class FloatToIntOp : std::uint8_t {
  F32ToI32,
  F32ToI64,
  F64ToI32,
  F64ToI64,
  F32ToU32,
  F32ToU64,
  F64ToU32,
  F64ToU64
};

// One scalar floating-point argument and one integer result. Signed
// conversions truncate toward zero for finite values whose truncated result
// is representable in the destination type. Other inputs have no specified
// result. Unsigned conversions are explicitly unsupported.
struct FloatToIntIR {
  Target target{};
  Abi abi{};
  FloatToIntOp op{};
};

GPU_FLOAT_TO_INT_CODEGEN_HD inline Code encode_float_to_int(
    const FloatToIntIR& ir) noexcept {
  Code out{Status::Ok, 0, {0}};
  const bool x86 = ir.target == Target::X86_64 &&
                   (ir.abi == Abi::SysV || ir.abi == Abi::Win64);
  const bool arm = ir.target == Target::AArch64 && ir.abi == Abi::AAPCS64;
  if (!x86 && !arm) {
    out.status = Status::UnsupportedTargetAbi;
    return out;
  }

  if (ir.op != FloatToIntOp::F32ToI32 &&
      ir.op != FloatToIntOp::F32ToI64 &&
      ir.op != FloatToIntOp::F64ToI32 &&
      ir.op != FloatToIntOp::F64ToI64) {
    out.status = Status::UnsupportedOperation;
    return out;
  }

  const bool source64 = ir.op == FloatToIntOp::F64ToI32 ||
                        ir.op == FloatToIntOp::F64ToI64;
  const bool dest64 = ir.op == FloatToIntOp::F32ToI64 ||
                      ir.op == FloatToIntOp::F64ToI64;

  if (x86) {
    // Both ABIs pass the scalar FP argument in XMM0 and return the integer
    // in EAX/RAX. CVTTSS2SI/CVTTSD2SI truncate independently of MXCSR rounding.
    out.bytes[out.size++] = source64 ? 0xF2 : 0xF3;
    if (dest64) out.bytes[out.size++] = 0x48; // REX.W
    out.bytes[out.size++] = 0x0F;
    out.bytes[out.size++] = 0x2C;
    out.bytes[out.size++] = 0xC0; // EAX/RAX, XMM0
    out.bytes[out.size++] = 0xC3; // RET
    return out;
  }

  // AAPCS64 passes S0/D0 and returns W0/X0. FCVTZS truncates toward zero.
  std::uint32_t word = 0x1E380000u;
  if (source64) word |= 0x00400000u;
  if (dest64) word |= 0x80000000u;
  constexpr std::uint32_t ret = 0xD65F03C0u;
  for (unsigned i = 0; i < 4; ++i)
    out.bytes[out.size++] = static_cast<std::uint8_t>(word >> (8 * i));
  for (unsigned i = 0; i < 4; ++i)
    out.bytes[out.size++] = static_cast<std::uint8_t>(ret >> (8 * i));
  return out;
}

inline Code encode_float_to_int_cpu(const FloatToIntIR& ir) noexcept {
  return encode_float_to_int(ir);
}

// The return value describes CUDA transport/execution. Each output contains
// the status and bytes for its corresponding input record.
Status encode_float_to_int_batch_cuda(const FloatToIntIR* records,
                                     Code* results,
                                     std::size_t count) noexcept;

} // namespace gpu_compile

#undef GPU_FLOAT_TO_INT_CODEGEN_HD
