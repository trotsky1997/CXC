#pragma once

#include <cstddef>
#include <cstdint>

#if defined(__CUDACC__)
#define GPU_CONST_BINARY_HD __host__ __device__
#else
#define GPU_CONST_BINARY_HD
#endif

namespace gpu_compile {

enum class ConstBinaryOp : std::uint8_t { Add, Sub, And, Or, Xor, Mul };
enum class ConstBinaryTarget : std::uint8_t { X86_64, AArch64 };
enum class ConstBinaryAbi : std::uint8_t { SysV, Win64, AAPCS64 };
enum class ConstBinaryStatus : std::uint8_t {
  Ok,
  UnsupportedTargetAbi,
  UnsupportedOperation,
  InvalidArgument,
  CudaFailure
};

// Describes a one-argument integer leaf: arg0 OP constant, with the
// constant on the right. Width is either 32 or 64 bits.
struct ConstBinaryIR {
  ConstBinaryTarget target;
  ConstBinaryAbi abi;
  ConstBinaryOp op;
  std::uint8_t width = 32;
  std::uint64_t constant = 0;
};

// Shared by the host encoder and CUDA batch kernel.
struct ConstBinaryCode {
  ConstBinaryStatus status;
  std::uint8_t size;
  std::uint8_t bytes[32];
};

GPU_CONST_BINARY_HD inline void const_binary_emit8(ConstBinaryCode& out,
                                                    std::uint8_t value) {
  if (out.size < sizeof(out.bytes)) out.bytes[out.size++] = value;
}

GPU_CONST_BINARY_HD inline void const_binary_emit32(ConstBinaryCode& out,
                                                     std::uint32_t value) {
  for (unsigned i = 0; i < 4; ++i)
    const_binary_emit8(out, static_cast<std::uint8_t>(value >> (8 * i)));
}

GPU_CONST_BINARY_HD inline ConstBinaryCode encode_const_binary(
    const ConstBinaryIR& ir) {
  ConstBinaryCode out{ConstBinaryStatus::Ok, 0, {0}};
  const bool x86 = ir.target == ConstBinaryTarget::X86_64 &&
                   (ir.abi == ConstBinaryAbi::SysV || ir.abi == ConstBinaryAbi::Win64);
  const bool arm = ir.target == ConstBinaryTarget::AArch64 &&
                   ir.abi == ConstBinaryAbi::AAPCS64;
  if (!x86 && !arm) {
    out.status = ConstBinaryStatus::UnsupportedTargetAbi;
    return out;
  }
  if (ir.width != 32 && ir.width != 64) {
    out.status = ConstBinaryStatus::UnsupportedOperation;
    return out;
  }
  if (ir.op != ConstBinaryOp::Add && ir.op != ConstBinaryOp::Sub &&
      ir.op != ConstBinaryOp::And && ir.op != ConstBinaryOp::Or &&
      ir.op != ConstBinaryOp::Xor && ir.op != ConstBinaryOp::Mul) {
    out.status = ConstBinaryStatus::UnsupportedOperation;
    return out;
  }

  const bool wide = ir.width == 64;
  if (x86) {
    // Move the ABI input to the integer return register before using RCX.
    if (wide) const_binary_emit8(out, 0x48);
    const_binary_emit8(out, 0x89);
    const_binary_emit8(out, ir.abi == ConstBinaryAbi::SysV ? 0xF8 : 0xC8);
    if (wide) const_binary_emit8(out, 0x48);
    const_binary_emit8(out, 0xB9);
    const unsigned immediate_bytes = wide ? 8 : 4;
    for (unsigned i = 0; i < immediate_bytes; ++i)
      const_binary_emit8(out, static_cast<std::uint8_t>(ir.constant >> (8 * i)));
    if (wide) const_binary_emit8(out, 0x48);
    switch (ir.op) {
      case ConstBinaryOp::Add: const_binary_emit8(out, 0x01); break;
      case ConstBinaryOp::Sub: const_binary_emit8(out, 0x29); break;
      case ConstBinaryOp::And: const_binary_emit8(out, 0x21); break;
      case ConstBinaryOp::Or:  const_binary_emit8(out, 0x09); break;
      case ConstBinaryOp::Xor: const_binary_emit8(out, 0x31); break;
      case ConstBinaryOp::Mul:
        const_binary_emit8(out, 0x0F); const_binary_emit8(out, 0xAF); break;
    }
    // Most opcodes encode dest in r/m and source in reg. IMUL uses the
    // conventional reg=destination, r/m=source form.
    const_binary_emit8(out, ir.op == ConstBinaryOp::Mul ? 0xC1 : 0xC8);
    const_binary_emit8(out, 0xC3);
    return out;
  }

  // AAPCS64: argument/result is W0/X0, scratch is W9/X9. MOVZ followed by
  // MOVK for each remaining nonzero 16-bit lane materializes the constant.
  const std::uint64_t value = wide ? ir.constant : static_cast<std::uint32_t>(ir.constant);
  bool emitted = false;
  const unsigned lanes = wide ? 4 : 2;
  for (unsigned lane = 0; lane < lanes; ++lane) {
    const std::uint32_t part = static_cast<std::uint32_t>((value >> (lane * 16)) & 0xffffu);
    if (part == 0 && (emitted || lane != 0)) continue;
    const std::uint32_t base = (lane == 0 && !emitted)
        ? (wide ? 0xD2800000u : 0x52800000u)
        : (wide ? 0xF2800000u : 0x72800000u);
    const std::uint32_t word = base | (lane << 21) | (part << 5) | 9u;
    const_binary_emit32(out, word);
    emitted = true;
  }
  if (!emitted) {
    const_binary_emit32(out, wide ? 0xD2800009u : 0x52800009u);
    emitted = true;
  }
  std::uint32_t opword = 0;
  switch (ir.op) {
    case ConstBinaryOp::Add: opword = wide ? 0x8B090000u : 0x0B090000u; break;
    case ConstBinaryOp::Sub: opword = wide ? 0xCB090000u : 0x4B090000u; break;
    case ConstBinaryOp::And: opword = wide ? 0x8A090000u : 0x0A090000u; break;
    case ConstBinaryOp::Or:  opword = wide ? 0xAA090000u : 0x2A090000u; break;
    case ConstBinaryOp::Xor: opword = wide ? 0xCA090000u : 0x4A090000u; break;
    case ConstBinaryOp::Mul: opword = wide ? 0x9B097C00u : 0x1B097C00u; break;
  }
  const_binary_emit32(out, opword);
  const_binary_emit32(out, 0xD65F03C0u); // ret
  return out;
}

ConstBinaryStatus encode_const_binary_batch_cuda(const ConstBinaryIR* records,
                                                  ConstBinaryCode* results,
                                                  std::size_t count);

} // namespace gpu_compile

#undef GPU_CONST_BINARY_HD
