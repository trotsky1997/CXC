#pragma once

#include "binary_codegen.hpp"

#include <cstddef>
#include <cstdint>

#if defined(__CUDACC__)
#define GPU_SCALAR_LOAD_LEAF_HD __host__ __device__
#else
#define GPU_SCALAR_LOAD_LEAF_HD
#endif

namespace gpu_compile {

// A scalar leaf with one explicit pointer argument. Displacement is measured
// in bytes. The caller must supply a pointer for which the complete load is
// valid. The returned integer contains the loaded 32 or 64 bits.
struct ScalarLoadLeafIR {
  Target target = Target::X86_64;
  Abi abi = Abi::SysV;
  std::uint8_t width = 32;
  std::int64_t displacement = 0;
};

// Owns all emitted instruction bytes. Only bytes[0..size) are meaningful.
// A failed encoding has size zero and contains no executable function.
struct ScalarLoadLeafCode {
  Status status = Status::Ok;
  std::uint8_t size = 0;
  std::uint8_t bytes[16]{};
};

// Caller integration: construct ScalarLoadLeafIR only after recognizing a
// single ordinary integer load from the explicit pointer argument plus a
// constant byte displacement, followed by return of that load. Reject other
// effects, atomic loads, extra arguments and unsupported result types in the
// IR recognizer. Call encode_scalar_load_leaf and consume bytes only on Ok.
// The encoder does not dereference the argument or execute generated code.
GPU_SCALAR_LOAD_LEAF_HD inline ScalarLoadLeafCode encode_scalar_load_leaf(
    const ScalarLoadLeafIR& ir) noexcept {
  ScalarLoadLeafCode out{};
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
  const std::int64_t d = ir.displacement;
  if (x86) {
    // MOV EAX/RAX, [RDI/RCX + displacement]; RET.
    // Both argument registers permit ModR/M addressing without a SIB.
    if (d < -2147483648LL || d > 2147483647LL) {
      out.status = Status::InvalidArgument;
      return out;
    }
    const unsigned mod = d == 0 ? 0u : (d >= -128 && d <= 127 ? 1u : 2u);
    const unsigned base = ir.abi == Abi::SysV ? 7u : 1u;
    if (wide) out.bytes[out.size++] = 0x48;
    out.bytes[out.size++] = 0x8B;
    out.bytes[out.size++] = static_cast<std::uint8_t>((mod << 6) | base);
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

  // AAPCS64 uses X0 for the pointer and W0/X0 for the result. Prefer
  // unsigned scaled LDR when possible, then signed unscaled LDUR.
  const unsigned scale = wide ? 8u : 4u;
  std::uint32_t word = 0;
  if (d >= 0 && d <= static_cast<std::int64_t>(4095u * scale) &&
      (d % scale) == 0) {
    const std::uint32_t imm12 = static_cast<std::uint32_t>(d / scale);
    word = (wide ? 0xF9400000u : 0xB9400000u) | (imm12 << 10);
  } else if (d >= -256 && d <= 255) {
    const std::uint32_t imm9 = static_cast<std::uint32_t>(d) & 0x1FFu;
    word = (wide ? 0xF8400000u : 0xB8400000u) | (imm9 << 12);
  } else {
    out.status = Status::InvalidArgument;
    return out;
  }
  const std::uint32_t words[2] = {word, 0xD65F03C0u};
  for (unsigned i = 0; i < 2; ++i)
    for (unsigned b = 0; b < 4; ++b)
      out.bytes[out.size++] = static_cast<std::uint8_t>(words[i] >> (8 * b));
  return out;
}

// Host arrays must each contain count records. Per-record errors are stored
// in results. The return value reports batch transport or CUDA failures.
// An empty batch succeeds even when the pointers are null. On batch failure,
// results must be discarded. Link the CUDA translation unit to use this API.
Status encode_scalar_load_leaf_batch_cuda(const ScalarLoadLeafIR* records,
                                          ScalarLoadLeafCode* results,
                                          std::size_t count) noexcept;

} // namespace gpu_compile

#undef GPU_SCALAR_LOAD_LEAF_HD
