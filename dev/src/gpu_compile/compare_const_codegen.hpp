#pragma once

#include "compare_codegen.hpp"

#include <cstddef>
#include <cstdint>

#if defined(__CUDACC__)
#define CXC_COMPARE_CONST_HD __host__ __device__
#else
#define CXC_COMPARE_CONST_HD
#endif

namespace cxc::gpu_compile {

// One direct integer argument, compared against a right-hand constant.
// Width is 32 or 64 bits. The result is an i64 containing exactly 0 or 1.
// The constant is interpreted as a width-bit pattern. Signed operations use
// two's-complement ordering, and 32-bit operations ignore the upper 32 bits.
struct CompareConstIR {
  CompareTarget target{};
  CompareAbi abi{};
  CompareOp op{};
  std::uint8_t width = 32;
  std::uint64_t constant = 0;
};

struct CompareConstCode {
  std::uint8_t bytes[32]{};
  std::uint8_t size{};
  CompareStatus status{CompareStatus::ok};
};

namespace detail {

CXC_COMPARE_CONST_HD inline void compare_const_emit8(CompareConstCode& out,
                                                     std::uint8_t value) noexcept {
  out.bytes[out.size++] = value;
}

CXC_COMPARE_CONST_HD inline void compare_const_emit32(CompareConstCode& out,
                                                      std::uint32_t value) noexcept {
  for (unsigned i = 0; i < 4; ++i)
    compare_const_emit8(out, static_cast<std::uint8_t>(value >> (8 * i)));
}

CXC_COMPARE_CONST_HD inline CompareConstCode encode_compare_const(
    const CompareConstIR& ir) noexcept {
  CompareConstCode out{};
  const bool x86 = ir.target == CompareTarget::x86_64 &&
                   (ir.abi == CompareAbi::sysv || ir.abi == CompareAbi::win64);
  const bool arm = ir.target == CompareTarget::aarch64 && ir.abi == CompareAbi::aapcs64;
  if (!x86 && !arm) {
    out.status = CompareStatus::unsupported_target_abi;
    return out;
  }
  if ((ir.width != 32 && ir.width != 64) ||
      static_cast<unsigned>(ir.op) > static_cast<unsigned>(CompareOp::uge)) {
    out.status = CompareStatus::unsupported_operation;
    return out;
  }

  const bool wide = ir.width == 64;
  std::uint8_t cc = 0;
  std::uint8_t cond = 0;
  switch (ir.op) {
    case CompareOp::eq:  cc = 0x94; cond = 0; break;
    case CompareOp::ne:  cc = 0x95; cond = 1; break;
    case CompareOp::lt:  cc = 0x9C; cond = 11; break;
    case CompareOp::le:  cc = 0x9E; cond = 13; break;
    case CompareOp::gt:  cc = 0x9F; cond = 12; break;
    case CompareOp::ge:  cc = 0x9D; cond = 10; break;
    case CompareOp::ult: cc = 0x92; cond = 3; break;
    case CompareOp::ule: cc = 0x96; cond = 9; break;
    case CompareOp::ugt: cc = 0x97; cond = 8; break;
    case CompareOp::uge: cc = 0x93; cond = 2; break;
  }

  if (x86) {
    // Copy arg0 to RAX before using RCX as a volatile scratch register.
    if (wide) compare_const_emit8(out, 0x48);
    compare_const_emit8(out, 0x89);
    compare_const_emit8(out, ir.abi == CompareAbi::sysv ? 0xF8 : 0xC8);
    // MOV RCX, imm64 or MOV ECX, imm32 supports every width-bit pattern.
    if (wide) compare_const_emit8(out, 0x48);
    compare_const_emit8(out, 0xB9);
    for (unsigned i = 0; i < (wide ? 8u : 4u); ++i)
      compare_const_emit8(out, static_cast<std::uint8_t>(ir.constant >> (8 * i)));
    // CMP RAX, RCX (or EAX, ECX) computes arg0 - constant for flags.
    if (wide) compare_const_emit8(out, 0x48);
    compare_const_emit8(out, 0x39);
    compare_const_emit8(out, 0xC8);
    compare_const_emit8(out, 0x0F);
    compare_const_emit8(out, cc);
    compare_const_emit8(out, 0xC0); // SETcc AL
    compare_const_emit8(out, 0x0F);
    compare_const_emit8(out, 0xB6);
    compare_const_emit8(out, 0xC0); // MOVZX EAX, AL clears the upper 32 bits
    compare_const_emit8(out, 0xC3);
    return out;
  }

  // Materialize the constant in volatile W9/X9 using MOVZ and MOVK.
  // The first instruction initializes all lanes, including for zero.
  const unsigned lanes = wide ? 4u : 2u;
  for (unsigned lane = 0; lane < lanes; ++lane) {
    const std::uint32_t part = static_cast<std::uint32_t>(
        (ir.constant >> (16 * lane)) & 0xffffu);
    if (lane != 0 && part == 0) continue;
    const std::uint32_t base = lane == 0
        ? (wide ? 0xD2800000u : 0x52800000u)
        : (wide ? 0xF2800000u : 0x72800000u);
    compare_const_emit32(out, base | (lane << 21) | (part << 5) | 9u);
  }
  // CMP W0/WX0, W9/X9 is SUBS with the destination set to the zero register.
  compare_const_emit32(out, wide ? 0xEB09001Fu : 0x6B09001Fu);
  // CSET W0, condition is CSINC W0, WZR, WZR, inverted condition.
  // Writing W0 also clears the upper half of X0.
  compare_const_emit32(out, 0x1A9F07E0u | (static_cast<std::uint32_t>(cond ^ 1u) << 12));
  compare_const_emit32(out, 0xD65F03C0u); // RET
  return out;
}

} // namespace detail

inline CompareConstCode encode_compare_const_cpu(const CompareConstIR& ir) noexcept {
  return detail::encode_compare_const(ir);
}

// Host arrays of count records. The return value describes batch transport;
// individual encoding errors are reported in each result's status.
CompareStatus encode_compare_const_batch_cuda(const CompareConstIR* records,
                                              CompareConstCode* results,
                                              std::size_t count) noexcept;

} // namespace cxc::gpu_compile

#undef CXC_COMPARE_CONST_HD
