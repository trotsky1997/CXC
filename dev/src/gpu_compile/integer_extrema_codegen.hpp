#pragma once

#include "binary_codegen.hpp"

#include <cstddef>
#include <cstdint>

#if defined(__CUDACC__)
#define GPU_INTEGER_EXTREMA_HD __host__ __device__
#else
#define GPU_INTEGER_EXTREMA_HD
#endif

namespace gpu_compile {

enum class IntegerExtremaOp : std::uint8_t { Min, Max };
enum class IntegerSignedness : std::uint8_t { Signed, Unsigned };

// A two-argument integer leaf. Both arguments and the result have the same
// width and signedness. Width is in bits and must be 32 or 64.
struct IntegerExtremaIR {
  Target target = Target::X86_64;
  Abi abi = Abi::SysV;
  IntegerExtremaOp op = IntegerExtremaOp::Min;
  IntegerSignedness signedness = IntegerSignedness::Signed;
  std::uint8_t width = 32;
};

// Encode a leaf using the ordinary scalar calling convention. On failure,
// size is zero. On success, the instruction stream includes the return.
GPU_INTEGER_EXTREMA_HD inline Code encode_integer_extrema(
    const IntegerExtremaIR& ir) noexcept {
  Code out{Status::Ok, 0, {0}};
  const bool x86 = ir.target == Target::X86_64 &&
                   (ir.abi == Abi::SysV || ir.abi == Abi::Win64);
  const bool arm = ir.target == Target::AArch64 && ir.abi == Abi::AAPCS64;
  if (!x86 && !arm) {
    out.status = Status::UnsupportedTargetAbi;
    return out;
  }
  if ((ir.width != 32 && ir.width != 64) ||
      (ir.op != IntegerExtremaOp::Min && ir.op != IntegerExtremaOp::Max) ||
      (ir.signedness != IntegerSignedness::Signed &&
       ir.signedness != IntegerSignedness::Unsigned)) {
    out.status = Status::UnsupportedOperation;
    return out;
  }

  const bool wide = ir.width == 64;
  const bool is_signed = ir.signedness == IntegerSignedness::Signed;
  const bool is_min = ir.op == IntegerExtremaOp::Min;

  if (x86) {
    const bool win = ir.abi == Abi::Win64;
    // MOV eax/rax, first argument.
    if (wide) out.bytes[out.size++] = 0x48;
    out.bytes[out.size++] = 0x89;
    out.bytes[out.size++] = win ? 0xC8 : 0xF8;

    // CMP eax/rax, second argument. SysV uses ESI/RSI, Win64 EDX/RDX.
    if (wide) out.bytes[out.size++] = 0x48;
    out.bytes[out.size++] = 0x39;
    out.bytes[out.size++] = win ? 0xD0 : 0xF0;

    // Replace the first argument with the second when it is more extreme.
    // Signed min uses G and signed max uses L. Unsigned min uses A and
    // unsigned max uses B. Equality leaves the first argument in place.
    if (wide) out.bytes[out.size++] = 0x48;
    out.bytes[out.size++] = 0x0F;
    out.bytes[out.size++] = static_cast<std::uint8_t>(
        is_signed ? (is_min ? 0x4F : 0x4C) : (is_min ? 0x47 : 0x42));
    out.bytes[out.size++] = win ? 0xC2 : 0xC6;
    out.bytes[out.size++] = 0xC3;
    return out;
  }

  // AAPCS64 uses W0/W1 or X0/X1 for the arguments and W0/X0 for the result.
  // CMP is SUBS with the destination set to the zero register.
  const std::uint32_t cmp = wide ? 0xEB01001Fu : 0x6B01001Fu;
  // CSEL selects the first argument when LT/GE (signed) or LO/HS
  // (unsigned) holds. The second argument is selected otherwise.
  const std::uint32_t cond = is_signed ? (is_min ? 0xBu : 0xAu)
                                       : (is_min ? 0x3u : 0x2u);
  const std::uint32_t csel = (wide ? 0x9A810000u : 0x1A810000u) |
                             (cond << 12);
  const std::uint32_t words[3] = {cmp, csel, 0xD65F03C0u};
  for (unsigned i = 0; i < 3; ++i)
    for (unsigned b = 0; b < 4; ++b)
      out.bytes[out.size++] = static_cast<std::uint8_t>(words[i] >> (8 * b));
  return out;
}

inline Code encode_integer_extrema_cpu(const IntegerExtremaIR& ir) noexcept {
  return encode_integer_extrema(ir);
}

// Host arrays of count records. The return value describes the CUDA batch
// operation. Each result has its own encoding status. Empty batches succeed
// even when the pointers are null.
Status encode_integer_extrema_batch_cuda(const IntegerExtremaIR* records,
                                         Code* results,
                                         std::size_t count) noexcept;

} // namespace gpu_compile

#undef GPU_INTEGER_EXTREMA_HD
