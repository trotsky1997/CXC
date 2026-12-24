#pragma once

#include "compare_codegen.hpp"

#include <cstddef>
#include <cstdint>

#if defined(__CUDACC__)
#define CXC_WIDE_COMPARE_CONST_HD __host__ __device__
#else
#define CXC_WIDE_COMPARE_CONST_HD
#endif

namespace cxc::gpu_compile {

// Compare one 64-bit integer argument with a full-width constant and return
// a canonical i64 boolean (exactly 0 or 1).
struct WideCompareConstIR {
  CompareTarget target{};
  CompareAbi abi{};
  CompareOp op{};
  std::uint64_t constant = 0;
};

struct WideCompareConstCode {
  std::uint8_t bytes[32]{};
  std::uint8_t size{};
  CompareStatus status{CompareStatus::ok};
};

namespace detail {

CXC_WIDE_COMPARE_CONST_HD inline void wide_compare_const_emit8(
    WideCompareConstCode& out, std::uint8_t value) noexcept {
  out.bytes[out.size++] = value;
}

CXC_WIDE_COMPARE_CONST_HD inline void wide_compare_const_emit32(
    WideCompareConstCode& out, std::uint32_t value) noexcept {
  for (unsigned i = 0; i < 4; ++i)
    wide_compare_const_emit8(out, static_cast<std::uint8_t>(value >> (8 * i)));
}

CXC_WIDE_COMPARE_CONST_HD inline WideCompareConstCode encode_wide_compare_const(
    const WideCompareConstIR& ir) noexcept {
  WideCompareConstCode out{};
  const bool x86 = ir.target == CompareTarget::x86_64 &&
                   (ir.abi == CompareAbi::sysv || ir.abi == CompareAbi::win64);
  const bool arm = ir.target == CompareTarget::aarch64 && ir.abi == CompareAbi::aapcs64;
  if (!x86 && !arm) {
    out.status = CompareStatus::unsupported_target_abi;
    return out;
  }
  if (static_cast<unsigned>(ir.op) > static_cast<unsigned>(CompareOp::uge)) {
    out.status = CompareStatus::unsupported_operation;
    return out;
  }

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
    // SysV arg0 is RDI; Win64 arg0 is RCX. Copy it to RAX before
    // loading the full immediate into volatile RCX.
    wide_compare_const_emit8(out, 0x48);
    wide_compare_const_emit8(out, 0x89);
    wide_compare_const_emit8(out, ir.abi == CompareAbi::sysv ? 0xF8 : 0xC8);
    wide_compare_const_emit8(out, 0x48);
    wide_compare_const_emit8(out, 0xB9);
    for (unsigned i = 0; i < 8; ++i)
      wide_compare_const_emit8(out, static_cast<std::uint8_t>(ir.constant >> (8 * i)));
    // CMP RAX, RCX computes arg0 - constant.
    wide_compare_const_emit8(out, 0x48);
    wide_compare_const_emit8(out, 0x39);
    wide_compare_const_emit8(out, 0xC8);
    wide_compare_const_emit8(out, 0x0F);
    wide_compare_const_emit8(out, cc);
    wide_compare_const_emit8(out, 0xC0);
    wide_compare_const_emit8(out, 0x0F);
    wide_compare_const_emit8(out, 0xB6);
    wide_compare_const_emit8(out, 0xC0);
    wide_compare_const_emit8(out, 0xC3);
    return out;
  }

  // Materialize X9 with MOVZ followed by only the required MOVK lanes.
  // MOVZ in lane zero initializes all other lanes to zero.
  for (unsigned lane = 0; lane < 4; ++lane) {
    const std::uint32_t part = static_cast<std::uint32_t>(
        (ir.constant >> (16 * lane)) & 0xffffu);
    if (lane != 0 && part == 0) continue;
    const std::uint32_t base = lane == 0 ? 0xD2800000u : 0xF2800000u;
    wide_compare_const_emit32(out, base | (lane << 21) | (part << 5) | 9u);
  }
  wide_compare_const_emit32(out, 0xEB09001Fu); // CMP X0, X9
  wide_compare_const_emit32(
      out, 0x1A9F07E0u | (static_cast<std::uint32_t>(cond ^ 1u) << 12));
  wide_compare_const_emit32(out, 0xD65F03C0u); // RET
  return out;
}

} // namespace detail

inline WideCompareConstCode encode_wide_compare_const_cpu(
    const WideCompareConstIR& ir) noexcept {
  return detail::encode_wide_compare_const(ir);
}

// Host arrays of count records. Batch transport status is returned here;
// encoding errors are represented in each result.
CompareStatus encode_wide_compare_const_batch_cuda(
    const WideCompareConstIR* records, WideCompareConstCode* results,
    std::size_t count) noexcept;

} // namespace cxc::gpu_compile

#undef CXC_WIDE_COMPARE_CONST_HD
