#pragma once

#include <cstddef>
#include <cstdint>

#if defined(__CUDACC__)
#define GPU_SHIFT_CONST_HD __host__ __device__
#else
#define GPU_SHIFT_CONST_HD
#endif

namespace gpu_compile {

enum class ShiftConstOp : std::uint8_t { Shl, Shr, UShr };
enum class ShiftConstTarget : std::uint8_t { X86_64, AArch64 };
enum class ShiftConstAbi : std::uint8_t { SysV, Win64, AAPCS64 };
enum class ShiftConstStatus : std::uint8_t {
  Ok,
  UnsupportedTargetAbi,
  UnsupportedOperation,
  InvalidArgument,
  CudaFailure
};

// Describes arg0 shifted by an immediate count. Shr is arithmetic right shift;
// UShr is logical right shift. Width is either 32 or 64 bits.
struct ShiftConstIR {
  ShiftConstTarget target;
  ShiftConstAbi abi;
  ShiftConstOp op;
  std::uint8_t width = 32;
  std::uint8_t amount = 0;
};

struct ShiftConstCode {
  ShiftConstStatus status;
  std::uint8_t size;
  std::uint8_t bytes[32];
};

GPU_SHIFT_CONST_HD inline void shift_const_emit8(ShiftConstCode& out,
                                                 std::uint8_t value) {
  if (out.size < sizeof(out.bytes)) out.bytes[out.size++] = value;
}

GPU_SHIFT_CONST_HD inline void shift_const_emit32(ShiftConstCode& out,
                                                  std::uint32_t value) {
  for (unsigned i = 0; i < 4; ++i)
    shift_const_emit8(out, static_cast<std::uint8_t>(value >> (8 * i)));
}

GPU_SHIFT_CONST_HD inline ShiftConstCode encode_shift_const(const ShiftConstIR& ir) {
  ShiftConstCode out{ShiftConstStatus::Ok, 0, {0}};
  const bool x86 = ir.target == ShiftConstTarget::X86_64 &&
                   (ir.abi == ShiftConstAbi::SysV || ir.abi == ShiftConstAbi::Win64);
  const bool arm = ir.target == ShiftConstTarget::AArch64 &&
                   ir.abi == ShiftConstAbi::AAPCS64;
  if (!x86 && !arm) {
    out.status = ShiftConstStatus::UnsupportedTargetAbi;
    return out;
  }
  if (ir.width != 32 && ir.width != 64) {
    out.status = ShiftConstStatus::UnsupportedOperation;
    return out;
  }
  if (ir.op != ShiftConstOp::Shl && ir.op != ShiftConstOp::Shr &&
      ir.op != ShiftConstOp::UShr) {
    out.status = ShiftConstStatus::UnsupportedOperation;
    return out;
  }
  if (ir.amount >= ir.width) {
    out.status = ShiftConstStatus::InvalidArgument;
    return out;
  }

  const bool wide = ir.width == 64;
  if (x86) {
    // Move the first ABI argument from EDI/RDI or ECX/RCX to EAX/RAX.
    if (wide) shift_const_emit8(out, 0x48);
    shift_const_emit8(out, 0x89);
    shift_const_emit8(out, ir.abi == ShiftConstAbi::SysV ? 0xF8 : 0xC8);
    // D1/C1 encode the immediate shift in the return register.
    if (wide) shift_const_emit8(out, 0x48);
    const std::uint8_t group = ir.op == ShiftConstOp::Shl ? 4 :
                               ir.op == ShiftConstOp::Shr ? 7 : 5;
    shift_const_emit8(out, ir.amount == 1 ? 0xD1 : 0xC1);
    shift_const_emit8(out, static_cast<std::uint8_t>(0xC0u | (group << 3)));
    if (ir.amount != 1) shift_const_emit8(out, ir.amount);
    shift_const_emit8(out, 0xC3);
    return out;
  }

  // AArch64 UBFM aliases implement LSL and LSR; SBFM implements ASR.
  // Shifts by zero are encoded as a move so the emitted function stays valid.
  if (ir.amount == 0) {
    shift_const_emit32(out, wide ? 0xAA0003E0u : 0x2A0003E0u); // mov x0/w0,x0/w0
  } else {
    const unsigned n = ir.width;
    const unsigned immr = ir.op == ShiftConstOp::Shl ? (n - ir.amount) % n : ir.amount;
    const unsigned imms = ir.op == ShiftConstOp::Shl ? (n - 1 - ir.amount) : (n - 1);
    const std::uint32_t base = ir.op == ShiftConstOp::UShr
        ? (wide ? 0xD3400000u : 0x53000000u)
        : ir.op == ShiftConstOp::Shr
            ? (wide ? 0x93400000u : 0x13000000u)
            : (wide ? 0xD3400000u : 0x53000000u);
    shift_const_emit32(out, base | (immr << 16) | (imms << 10));
  }
  shift_const_emit32(out, 0xD65F03C0u); // ret
  return out;
}

ShiftConstStatus encode_shift_const_batch_cuda(const ShiftConstIR* records,
                                                ShiftConstCode* results,
                                                std::size_t count);

} // namespace gpu_compile

#undef GPU_SHIFT_CONST_HD
