#pragma once

#include "binary_codegen.hpp"

#include <cstddef>
#include <cstdint>

#if defined(__CUDACC__)
#define GPU_SCALAR_STORE_LEAF_HD __host__ __device__
#else
#define GPU_SCALAR_STORE_LEAF_HD
#endif

namespace gpu_compile {

// Encodes a void leaf with signature void fn(void* destination, scalar value).
// The function stores exactly 4 or 8 bytes at destination + displacement and
// returns normally. Pointer provenance, alignment, and writable storage remain
// the caller's responsibility.
enum class ScalarStoreWidth : std::uint8_t { I32, I64 };

struct ScalarStoreLeafIR {
  Target target = Target::X86_64;
  Abi abi = Abi::SysV;
  ScalarStoreWidth width = ScalarStoreWidth::I32;
  std::int64_t displacement = 0;
};

// Twenty bytes cover AArch64's address-materialization, store, and RET.
struct ScalarStoreLeafCode {
  Status status = Status::Ok;
  std::uint8_t size = 0;
  std::uint8_t bytes[20]{};
};

// Returns UnsupportedTargetAbi for unsupported ABI combinations, and
// InvalidArgument for a displacement not exactly representable by the chosen
// instruction sequence or an invalid width.
GPU_SCALAR_STORE_LEAF_HD inline ScalarStoreLeafCode encode_scalar_store_leaf(
    const ScalarStoreLeafIR& ir) noexcept {
  ScalarStoreLeafCode out{};
  const bool x86 = ir.target == Target::X86_64 &&
                   (ir.abi == Abi::SysV || ir.abi == Abi::Win64);
  const bool arm = ir.target == Target::AArch64 && ir.abi == Abi::AAPCS64;
  if (!x86 && !arm) {
    out.status = Status::UnsupportedTargetAbi;
    return out;
  }
  if (ir.width != ScalarStoreWidth::I32 && ir.width != ScalarStoreWidth::I64) {
    out.status = Status::InvalidArgument;
    return out;
  }

  if (x86) {
    const std::int64_t d = ir.displacement;
    if (d < (-2147483647LL - 1) || d > 2147483647LL) {
      out.status = Status::InvalidArgument;
      return out;
    }
    // Destination/value use the first two integer argument registers.
    const unsigned base = ir.abi == Abi::SysV ? 7u : 1u;
    const unsigned value = ir.abi == Abi::SysV ? 6u : 2u;
    const bool wide = ir.width == ScalarStoreWidth::I64;
    const unsigned mod = d == 0 ? 0u : (d >= -128 && d <= 127 ? 1u : 2u);
    out.bytes[out.size++] = static_cast<std::uint8_t>(0x40u | (wide ? 8u : 0u) |
                                                       ((value >= 8u) ? 4u : 0u));
    out.bytes[out.size++] = 0x89; // MOV r/m32 or r/m64, r32 or r64
    out.bytes[out.size++] = static_cast<std::uint8_t>((mod << 6) | ((value & 7u) << 3) | (base & 7u));
    if (mod == 1u) {
      out.bytes[out.size++] = static_cast<std::uint8_t>(d);
    } else if (mod == 2u) {
      const std::uint32_t bits = static_cast<std::uint32_t>(d);
      for (unsigned i = 0; i < 4; ++i)
        out.bytes[out.size++] = static_cast<std::uint8_t>(bits >> (8u * i));
    }
    out.bytes[out.size++] = 0xC3;
    return out;
  }

  // AAPCS64: x0 is destination and w1/x1 is the scalar. Materialize the
  // effective address in x2 so the explicit displacement is preserved exactly.
  const std::int64_t d = ir.displacement;
  if (d < -16773120LL || d > 16773120LL) {
    out.status = Status::InvalidArgument;
    return out;
  }
  const std::uint32_t magnitude = static_cast<std::uint32_t>(d < 0 ? -d : d);
  const bool shifted = magnitude > 4095u;
  if (shifted && (magnitude & 4095u) != 0u) {
    out.status = Status::InvalidArgument;
    return out;
  }
  const auto emit_word=[&](std::uint32_t word) {
    for(unsigned b=0;b<4;++b)out.bytes[out.size++]=static_cast<std::uint8_t>(word>>(8u*b));
  };
  const std::uint32_t reg=magnitude==0u?0u:2u;
  if(magnitude!=0u) {
    const auto adjust=(d<0?0xD1000002u:0x91000002u)|
        (shifted?(1u<<22):0u)|((shifted?magnitude>>12:magnitude)<<10);
    emit_word(adjust);
  }
  emit_word((ir.width==ScalarStoreWidth::I64?0xF9000001u:0xB9000001u)|(reg<<5));
  emit_word(0xD65F03C0u);
  return out;
}

// The caller supplies host records and result storage. CUDA transport status
// is returned separately from per-record status.
Status encode_scalar_store_leaf_batch_cuda(const ScalarStoreLeafIR* records,
                                           ScalarStoreLeafCode* results,
                                           std::size_t count) noexcept;

} // namespace gpu_compile

#undef GPU_SCALAR_STORE_LEAF_HD
