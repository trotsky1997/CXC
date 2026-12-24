#pragma once

#include "binary_codegen.hpp"

#include <cstddef>
#include <cstdint>

#if defined(__CUDACC__)
#define CXC_AARCH64_LEAF_HD __host__ __device__
#else
#define CXC_AARCH64_LEAF_HD
#endif

namespace gpu_compile {

// Shared three-register A64 integer operation. Only the supported
// register-only arithmetic operations are passed by the native block encoder.
CXC_AARCH64_LEAF_HD inline std::uint32_t aarch64_integer_word(
    BinaryOp op,unsigned width,unsigned destination,unsigned left,unsigned right) noexcept {
    const bool wide=width==64;
    std::uint32_t base=0;
    switch(op) {
    case BinaryOp::Add: base=wide?0x8b000000u:0x0b000000u; break;
    case BinaryOp::Sub: base=wide?0xcb000000u:0x4b000000u; break;
    case BinaryOp::And: base=wide?0x8a000000u:0x0a000000u; break;
    case BinaryOp::Or: base=wide?0xaa000000u:0x2a000000u; break;
    case BinaryOp::Xor: base=wide?0xca000000u:0x4a000000u; break;
    case BinaryOp::Mul: base=wide?0x9b007c00u:0x1b007c00u; break;
    default: return 0;
    }
    return base|(right<<16)|(left<<5)|destination;
}

// AAPCS64 integer leaf. Code owns its fixed-size byte buffer and contains
// exactly two little-endian instructions on success. Width is in bits.
CXC_AARCH64_LEAF_HD inline Code encode_aarch64_integer_leaf(const IR& ir) noexcept {
  Code out{Status::Ok, 0, {0}};
  if (ir.target != Target::AArch64 || ir.abi != Abi::AAPCS64) {
    out.status = Status::UnsupportedTargetAbi;
    return out;
  }
  if (ir.width != 32 && ir.width != 64) {
    out.status = Status::UnsupportedOperation;
    return out;
  }

  const auto instruction=aarch64_integer_word(ir.op,ir.width,0,0,1);
  if(!instruction) {out.status=Status::UnsupportedOperation;return out;}
  constexpr std::uint32_t ret = 0xD65F03C0u;
  for (unsigned i = 0; i < 4; ++i) {
    out.bytes[i] = static_cast<std::uint8_t>(instruction >> (8 * i));
    out.bytes[4 + i] = static_cast<std::uint8_t>(ret >> (8 * i));
  }
  out.size = 8;
  return out;
}

Code encode_aarch64_integer_leaf_cpu(const IR& ir) noexcept;

// Host arrays must each contain count elements when count is nonzero.
// Record-level errors are stored in the corresponding Code. The batch status
// describes argument or CUDA transport/execution failures.
Status encode_aarch64_integer_leaf_batch_cpu(const IR* records, Code* results,
                                             std::size_t count) noexcept;
Status encode_aarch64_integer_leaf_batch_cuda(const IR* records, Code* results,
                                              std::size_t count) noexcept;

} // namespace gpu_compile

#undef CXC_AARCH64_LEAF_HD
