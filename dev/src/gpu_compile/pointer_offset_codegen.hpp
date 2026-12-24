#pragma once

#include "binary_codegen.hpp"

#include <cstddef>
#include <cstdint>

#if defined(__CUDACC__)
#define GPU_POINTER_OFFSET_CODEGEN_HD __host__ __device__
#else
#define GPU_POINTER_OFFSET_CODEGEN_HD
#endif

namespace gpu_compile {

// The leaf returns base + index * scale + displacement in pointer-sized bytes.
// Arithmetic is modulo 2^64. The caller owns pointer validity and provenance.
struct PointerOffsetIR {
  Target target{};
  Abi abi{};
  std::uint8_t scale = 1;
  std::int64_t displacement = 0;
};

// AArch64 uses at most two instructions followed by RET. x86-64 uses LEA and RET.
struct PointerOffsetCode {
  Status status{Status::Ok};
  std::uint8_t size{};
  std::uint8_t bytes[16]{};
};

GPU_POINTER_OFFSET_CODEGEN_HD inline PointerOffsetCode encode_pointer_offset(
    const PointerOffsetIR& ir) noexcept {
  PointerOffsetCode out{Status::Ok, 0, {0}};
  const bool x86 = ir.target == Target::X86_64 &&
                   (ir.abi == Abi::SysV || ir.abi == Abi::Win64);
  const bool arm = ir.target == Target::AArch64 && ir.abi == Abi::AAPCS64;
  if (!x86 && !arm) {
    out.status = Status::UnsupportedTargetAbi;
    return out;
  }

  unsigned shift = 0;
  switch (ir.scale) {
    case 1: shift = 0; break;
    case 2: shift = 1; break;
    case 4: shift = 2; break;
    case 8: shift = 3; break;
    default:
      out.status = Status::InvalidArgument;
      return out;
  }

  const std::int64_t d = ir.displacement;
  if (x86) {
    // LEA RAX, [RDI + RSI*scale + disp] or [RCX + RDX*scale + disp].
    // Both ABI register pairs can be encoded directly in a SIB byte.
    if (d < -2147483648LL || d > 2147483647LL) {
      out.status = Status::InvalidArgument;
      return out;
    }
    const unsigned mod = d == 0 ? 0u : (d >= -128 && d <= 127 ? 1u : 2u);
    const unsigned base = ir.abi == Abi::SysV ? 7u : 1u;
    const unsigned index = ir.abi == Abi::SysV ? 6u : 2u;
    out.bytes[out.size++] = 0x48;
    out.bytes[out.size++] = 0x8D;
    out.bytes[out.size++] = static_cast<std::uint8_t>((mod << 6) | 0x04u);
    out.bytes[out.size++] = static_cast<std::uint8_t>((shift << 6) | (index << 3) | base);
    if (mod == 1) {
      out.bytes[out.size++] = static_cast<std::uint8_t>(d);
    } else if (mod == 2) {
      const std::uint32_t bits = static_cast<std::uint32_t>(d);
      for (unsigned i = 0; i < 4; ++i)
        out.bytes[out.size++] = static_cast<std::uint8_t>(bits >> (8 * i));
    }
    out.bytes[out.size++] = 0xC3;
    return out;
  }

  // ADD X0, X0, X1, LSL #shift. AAPCS64 passes the two arguments in X0/X1.
  // An optional ADD/SUB immediate handles magnitudes up to 4095, or
  // multiples of 4096 up to 4095 * 4096. Check bounds before negation.
  if (d < -16773120LL || d > 16773120LL) {
    out.status = Status::InvalidArgument;
    return out;
  }
  const std::uint32_t magnitude = static_cast<std::uint32_t>(d < 0 ? -d : d);
  const bool shifted = magnitude > 4095u;
  if (shifted && (magnitude & 4095u) != 0) {
    out.status = Status::InvalidArgument;
    return out;
  }
  const std::uint32_t add = 0x8B010000u | (shift << 10);
  for (unsigned i = 0; i < 4; ++i)
    out.bytes[out.size++] = static_cast<std::uint8_t>(add >> (8 * i));
  if (magnitude != 0) {
    const std::uint32_t imm = shifted ? magnitude >> 12 : magnitude;
    const std::uint32_t adjust = (d < 0 ? 0xD1000000u : 0x91000000u) |
                                 (shifted ? (1u << 22) : 0u) | (imm << 10);
    for (unsigned i = 0; i < 4; ++i)
      out.bytes[out.size++] = static_cast<std::uint8_t>(adjust >> (8 * i));
  }
  out.bytes[out.size++] = 0xC0;
  out.bytes[out.size++] = 0x03;
  out.bytes[out.size++] = 0x5F;
  out.bytes[out.size++] = 0xD6;
  return out;
}

// Host input and output arrays contain count records. Per-record encoding
// errors are reported in results; the return value reports CUDA batch status.
Status encode_pointer_offset_batch_cuda(const PointerOffsetIR* records,
                                        PointerOffsetCode* results,
                                        std::size_t count) noexcept;

} // namespace gpu_compile

#undef GPU_POINTER_OFFSET_CODEGEN_HD
