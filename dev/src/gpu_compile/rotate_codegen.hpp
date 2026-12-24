#pragma once

#include <cstddef>
#include <cstdint>

#if defined(__CUDACC__)
#define GPU_ROTATE_HD __host__ __device__
#else
#define GPU_ROTATE_HD
#endif

namespace gpu_compile {

enum class RotateOp : std::uint8_t { Rol, Ror };
enum class RotateTarget : std::uint8_t { X86_64, AArch64 };
enum class RotateAbi : std::uint8_t { SysV, Win64, AAPCS64 };
enum class RotateStatus : std::uint8_t {
  Ok,
  UnsupportedTargetAbi,
  UnsupportedOperation,
  InvalidArgument,
  CudaFailure
};

// Rotate the first integer argument and return it in the ABI return register.
// Width must be 32 or 64, and amount must be less than width.
struct RotateIR {
  RotateTarget target;
  RotateAbi abi;
  RotateOp op;
  std::uint8_t width = 32;
  std::uint8_t amount = 0;
};

struct RotateCode {
  RotateStatus status;
  std::uint8_t size;
  std::uint8_t bytes[32];
};

GPU_ROTATE_HD inline void rotate_emit8(RotateCode& out, std::uint8_t value) {
  if (out.size < sizeof(out.bytes)) out.bytes[out.size++] = value;
}

GPU_ROTATE_HD inline void rotate_emit32(RotateCode& out, std::uint32_t value) {
  for (unsigned i = 0; i < 4; ++i)
    rotate_emit8(out, static_cast<std::uint8_t>(value >> (8 * i)));
}

GPU_ROTATE_HD inline RotateCode encode_rotate(const RotateIR& ir) {
  RotateCode out{RotateStatus::Ok, 0, {0}};
  const bool x86 = ir.target == RotateTarget::X86_64 &&
                   (ir.abi == RotateAbi::SysV || ir.abi == RotateAbi::Win64);
  const bool arm = ir.target == RotateTarget::AArch64 && ir.abi == RotateAbi::AAPCS64;
  if (!x86 && !arm) {
    out.status = RotateStatus::UnsupportedTargetAbi;
    return out;
  }
  if ((ir.width != 32 && ir.width != 64) ||
      (ir.op != RotateOp::Rol && ir.op != RotateOp::Ror)) {
    out.status = RotateStatus::UnsupportedOperation;
    return out;
  }
  if (ir.amount >= ir.width) {
    out.status = RotateStatus::InvalidArgument;
    return out;
  }

  const bool wide = ir.width == 64;
  if (x86) {
    // MOV EAX, EDI/ECX or MOV RAX, RDI/RCX.
    if (wide) rotate_emit8(out, 0x48);
    rotate_emit8(out, 0x89);
    rotate_emit8(out, ir.abi == RotateAbi::SysV ? 0xF8 : 0xC8);
    // ROL is group /0, ROR is group /1. D1 has an implicit count of one.
    if (wide) rotate_emit8(out, 0x48);
    rotate_emit8(out, ir.amount == 1 ? 0xD1 : 0xC1);
    rotate_emit8(out, ir.op == RotateOp::Rol ? 0xC0 : 0xC8);
    if (ir.amount != 1) rotate_emit8(out, ir.amount);
    rotate_emit8(out, 0xC3); // RET
    return out;
  }

  // EXTR with identical source registers is the ROR alias. A left rotate
  // by k is a right rotate by (width - k) modulo width.
  const unsigned amount = ir.op == RotateOp::Ror || ir.amount == 0
      ? ir.amount : static_cast<unsigned>(ir.width - ir.amount);
  const std::uint32_t base = wide ? 0x93C00000u : 0x13800000u;
  // Rm = Rn = Rd = 0 (X0/W0 is both argument and return register).
  rotate_emit32(out, base | (static_cast<std::uint32_t>(amount) << 10));
  rotate_emit32(out, 0xD65F03C0u); // RET
  return out;
}

RotateStatus encode_rotate_batch_cuda(const RotateIR* records,
                                      RotateCode* results,
                                      std::size_t count);

} // namespace gpu_compile

#undef GPU_ROTATE_HD
