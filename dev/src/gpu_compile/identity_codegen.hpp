#pragma once

#include "binary_codegen.hpp"

#include <cstddef>
#include <cstdint>

#if defined(__CUDACC__)
#define GPU_IDENTITY_HD __host__ __device__
#else
#define GPU_IDENTITY_HD
#endif

namespace gpu_compile {

enum class IdentityScalar : std::uint8_t { I32, I64, F32, F64 };

// Arguments are direct scalars of the same type. argument_index is zero-based.
struct IdentityIR {
  Target target = Target::X86_64;
  Abi abi = Abi::SysV;
  IdentityScalar scalar = IdentityScalar::I32;
  std::uint8_t argument_count = 1;
  std::uint8_t argument_index = 0;
};

struct IdentityCode {
  Status status;
  std::uint8_t size;
  std::uint8_t bytes[16];
};

// Encode a leaf that returns one incoming argument under the normal ABI.
// The supported scalar types occupy one integer or floating-point register.
GPU_IDENTITY_HD inline IdentityCode encode_identity(const IdentityIR& ir) noexcept {
  IdentityCode out{Status::Ok, 0, {0}};
  const bool x86 = ir.target == Target::X86_64 &&
                   (ir.abi == Abi::SysV || ir.abi == Abi::Win64);
  const bool arm = ir.target == Target::AArch64 && ir.abi == Abi::AAPCS64;
  if (!x86 && !arm) {
    out.status = Status::UnsupportedTargetAbi;
    return out;
  }

  if (ir.scalar != IdentityScalar::I32 && ir.scalar != IdentityScalar::I64 &&
      ir.scalar != IdentityScalar::F32 && ir.scalar != IdentityScalar::F64) {
    out.status = Status::UnsupportedOperation;
    return out;
  }
  if (ir.argument_count < 1 || ir.argument_count > 3 ||
      ir.argument_index >= ir.argument_count) {
    out.status = Status::InvalidArgument;
    return out;
  }

  const bool wide = ir.scalar == IdentityScalar::I64 || ir.scalar == IdentityScalar::F64;
  const bool floating = ir.scalar == IdentityScalar::F32 || ir.scalar == IdentityScalar::F64;
  const unsigned index = ir.argument_index;

  // Scalar FP arg0 and AAPCS64 arg0 occupy the return register.
  if (index == 0 && (!x86 || floating)) {
    if (x86) {
      out.bytes[out.size++] = 0xC3;
    } else {
      const std::uint32_t ret = 0xD65F03C0u;
      for (unsigned b = 0; b < 4; ++b)
        out.bytes[out.size++] = static_cast<std::uint8_t>(ret >> (8 * b));
    }
    return out;
  }

  if (x86) {
    if (floating) {
      // MOVSS/MOVSD xmm0, xmm1 or xmm2. Only the scalar result is significant.
      out.bytes[out.size++] = wide ? 0xF2 : 0xF3;
      out.bytes[out.size++] = 0x0F;
      out.bytes[out.size++] = 0x10;
      out.bytes[out.size++] = static_cast<std::uint8_t>(0xC0u | index);
    } else {
      // MOV eax/rax, argument register. SysV uses RDI, RSI, RDX;
      // Win64 uses RCX, RDX, R8. The REX.R bit extends the source register.
      const unsigned source = ir.abi == Abi::SysV ? (index == 0 ? 7u : index == 1 ? 6u : 2u)
                                                  : (index == 0 ? 1u : index == 1 ? 2u : 8u);
      const bool extended = source >= 8;
      if (wide || extended)
        out.bytes[out.size++] = static_cast<std::uint8_t>(0x40u | (wide ? 8u : 0u) |
                                                          (extended ? 4u : 0u));
      out.bytes[out.size++] = 0x89;
      out.bytes[out.size++] = static_cast<std::uint8_t>(0xC0u | ((source & 7u) << 3));
    }
    out.bytes[out.size++] = 0xC3;
    return out;
  }

  // AAPCS64 uses Wn/Xn or Sn/Dn for the first three scalar arguments.
  // MOV W0/X0, Wn/Xn is the ORR-with-zero-register alias.
  // FMOV S0, Sn and FMOV D0, Dn preserve the scalar bit pattern.
  const std::uint32_t move = floating
      ? ((wide ? 0x1E604000u : 0x1E204000u) | (index << 5))
      : ((wide ? 0xAA0003E0u : 0x2A0003E0u) | (index << 16));
  const std::uint32_t words[2] = {move, 0xD65F03C0u};
  for (unsigned i = 0; i < 2; ++i)
    for (unsigned b = 0; b < 4; ++b)
      out.bytes[out.size++] = static_cast<std::uint8_t>(words[i] >> (8 * b));
  return out;
}

// Returns the batch transport status. Each result carries its own encoding status.
Status encode_identity_batch_cuda(const IdentityIR* records, IdentityCode* results,
                                  std::size_t count) noexcept;

} // namespace gpu_compile

#undef GPU_IDENTITY_HD
