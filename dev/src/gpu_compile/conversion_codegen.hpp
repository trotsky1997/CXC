#pragma once

#include "binary_codegen.hpp"

#include <cstddef>
#include <cstdint>

#if defined(__CUDACC__)
#define GPU_CONVERSION_CODEGEN_HD __host__ __device__
#else
#define GPU_CONVERSION_CODEGEN_HD
#endif

namespace gpu_compile {

enum class ConversionOp : std::uint8_t {
  SignExtendI32ToI64,
  ZeroExtendI32ToI64,
  TruncateI64ToI32
};

struct ConversionIR {
  Target target{};
  Abi abi{};
  ConversionOp op{};
};

// The largest supported sequence is eight bytes, including the return.
struct ConversionCode {
  Status status{Status::Ok};
  std::uint8_t size{};
  std::uint8_t bytes[8]{};
};

GPU_CONVERSION_CODEGEN_HD inline ConversionCode encode_conversion(
    const ConversionIR& ir) noexcept {
  ConversionCode out{Status::Ok, 0, {0}};
  const bool x86 = ir.target == Target::X86_64 &&
                   (ir.abi == Abi::SysV || ir.abi == Abi::Win64);
  const bool arm = ir.target == Target::AArch64 && ir.abi == Abi::AAPCS64;
  if (!x86 && !arm) {
    out.status = Status::UnsupportedTargetAbi;
    return out;
  }

  if (ir.op != ConversionOp::SignExtendI32ToI64 &&
      ir.op != ConversionOp::ZeroExtendI32ToI64 &&
      ir.op != ConversionOp::TruncateI64ToI32) {
    out.status = Status::UnsupportedOperation;
    return out;
  }

  if (x86) {
    // SysV uses EDI; Win64 uses ECX. Both return in RAX/EAX.
    if (ir.op == ConversionOp::SignExtendI32ToI64) {
      out.bytes[out.size++] = 0x48; // REX.W
      out.bytes[out.size++] = 0x63; // MOVSXD r64, r/m32
      out.bytes[out.size++] = ir.abi == Abi::SysV ? 0xC7 : 0xC1;
    } else {
      // Writing EAX clears its upper half for zero extension and truncation.
      out.bytes[out.size++] = 0x89;
      out.bytes[out.size++] = ir.abi == Abi::SysV ? 0xF8 : 0xC8;
    }
    out.bytes[out.size++] = 0xC3; // RET
    return out;
  }

  // AAPCS64 scalar arguments and results use W0/X0. SXTW sign extends W0;
  // writing W0 zeroes the upper half of X0 for both remaining operations.
  std::uint32_t word = 0;
  if (ir.op == ConversionOp::SignExtendI32ToI64) {
    word = 0x93407C00u; // SXTW X0, W0 (alias of SBFM)
  } else {
    // MOV W0, W0 (ORR W0, WZR, W0) preserves the low 32 bits
    // and explicitly clears the upper 32 bits of X0.
    word = 0x2A0003E0u;
  }
  for (unsigned i = 0; i < 4; ++i)
    out.bytes[out.size++] = static_cast<std::uint8_t>(word >> (8 * i));
  out.bytes[out.size++] = 0xC0;
  out.bytes[out.size++] = 0x03;
  out.bytes[out.size++] = 0x5F;
  out.bytes[out.size++] = 0xD6; // RET
  return out;
}

// Copies value-owned records to a CUDA encoder kernel and returns per-record
// status in results. The return value reports batch transfer/execution status.
Status encode_conversion_batch_cuda(const ConversionIR* records,
                                    ConversionCode* results,
                                    std::size_t count) noexcept;

} // namespace gpu_compile

#undef GPU_CONVERSION_CODEGEN_HD
