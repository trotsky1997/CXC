#pragma once

#include "binary_codegen.hpp"

#include <cstddef>
#include <cstdint>

#if defined(__CUDACC__)
#define GPU_INTEGER_MUL_ADD_HD __host__ __device__
#else
#define GPU_INTEGER_MUL_ADD_HD
#endif

namespace gpu_compile {

// A three-argument integer leaf computing a * b + c modulo 2^width.
// All arguments and the result have the same width, which must be 32 or 64.
struct IntegerMulAddIR {
  Target target = Target::X86_64;
  Abi abi = Abi::SysV;
  std::uint8_t width = 32;
};

// On failure, size is zero. Successful code includes the return instruction.
GPU_INTEGER_MUL_ADD_HD inline Code encode_integer_mul_add(
    const IntegerMulAddIR& ir) noexcept {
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
    const bool win = ir.abi == Abi::Win64;
    // Copy a to the return register: EDI/RCX -> EAX/RAX.
    if (wide) out.bytes[out.size++] = 0x48;
    out.bytes[out.size++] = 0x89;
    out.bytes[out.size++] = win ? 0xC8 : 0xF8;

    // Two-operand IMUL return,b. The low half is identical for signed and
    // unsigned multiplication, so this implements wrapping multiplication.
    if (wide) out.bytes[out.size++] = 0x48;
    out.bytes[out.size++] = 0x0F;
    out.bytes[out.size++] = 0xAF;
    out.bytes[out.size++] = win ? 0xC2 : 0xC6;

    // Add c: RDX/EDX on SysV, R8D/R8 on Win64.
    if (win) {
      if (wide) out.bytes[out.size++] = 0x4C;
      out.bytes[out.size++] = 0x01;
      out.bytes[out.size++] = 0xC0;
    } else {
      if (wide) out.bytes[out.size++] = 0x48;
      out.bytes[out.size++] = 0x01;
      out.bytes[out.size++] = 0xD0;
    }
    out.bytes[out.size++] = 0xC3;
    return out;
  }

  // AAPCS64: a, b, c arrive in W0/X0, W1/X1, W2/X2. MUL writes the low
  // width bits to W0/X0, then ADD wraps at that same width.
  const std::uint32_t mul = wide ? 0x9B017C00u : 0x1B017C00u;
  const std::uint32_t add = wide ? 0x8B020000u : 0x0B020000u;
  const std::uint32_t ret = 0xD65F03C0u;
  const std::uint32_t words[3] = {mul, add, ret};
  for (unsigned i = 0; i < 3; ++i)
    for (unsigned b = 0; b < 4; ++b)
      out.bytes[out.size++] = static_cast<std::uint8_t>(words[i] >> (8 * b));
  return out;
}

inline Code encode_integer_mul_add_cpu(const IntegerMulAddIR& ir) noexcept {
  return encode_integer_mul_add(ir);
}

// Host arrays of count records. The return value describes the CUDA batch
// operation; each result contains its own encoding status. Empty batches
// succeed even when both pointers are null.
Status encode_integer_mul_add_batch_cuda(const IntegerMulAddIR* records,
                                         Code* results,
                                         std::size_t count) noexcept;

} // namespace gpu_compile

#undef GPU_INTEGER_MUL_ADD_HD
