#pragma once

#include <cstddef>
#include <cstdint>

#if defined(__CUDACC__)
#define CXC_COMPARE_HD __host__ __device__
#else
#define CXC_COMPARE_HD
#endif

namespace cxc::gpu_compile {

enum class CompareTarget : std::uint8_t { x86_64, aarch64 };
enum class CompareAbi : std::uint8_t { sysv, win64, aapcs64 };
enum class CompareOp : std::uint8_t { eq, ne, lt, le, gt, ge, ult, ule, ugt, uge };
enum class CompareStatus : std::uint8_t {
  ok, unsupported_target_abi, unsupported_operation, invalid_argument, cuda_failure
};

// A leaf computes a canonical 0/1 comparison result from two equally wide
// integer arguments. Width is 32 or 64 bits; the return value is i64.
struct CompareIR {
  CompareTarget target{};
  CompareAbi abi{};
  CompareOp op{};
  std::uint8_t width = 32;
};

struct CompareCode {
  std::uint8_t bytes[32]{};
  std::uint8_t size{};
  CompareStatus status{CompareStatus::ok};
};

namespace detail {

CXC_COMPARE_HD inline CompareCode encode_compare(const CompareIR& ir) noexcept {
  CompareCode out{};
  const bool x86 = ir.target == CompareTarget::x86_64 &&
                   (ir.abi == CompareAbi::sysv || ir.abi == CompareAbi::win64);
  const bool arm = ir.target == CompareTarget::aarch64 && ir.abi == CompareAbi::aapcs64;
  if (!x86 && !arm) {
    out.status = CompareStatus::unsupported_target_abi;
    return out;
  }
  if (ir.op > CompareOp::uge || (ir.width != 32 && ir.width != 64)) {
    out.status = CompareStatus::unsupported_operation;
    return out;
  }

  if (x86) {
    const bool wide = ir.width == 64;
    // Copy argument 0 into the return register, then compare argument 1.
    // SysV: RDI/RSI; Win64: RCX/RDX. 32-bit writes zero-extend the result.
    if (wide) out.bytes[out.size++] = 0x48;
    out.bytes[out.size++] = 0x89;
    out.bytes[out.size++] = ir.abi == CompareAbi::sysv ? 0xF8 : 0xC8;
    if (wide) out.bytes[out.size++] = 0x48;
    out.bytes[out.size++] = 0x39;
    out.bytes[out.size++] = ir.abi == CompareAbi::sysv ? 0xF0 : 0xD0;
    std::uint8_t cc = 0;
    switch (ir.op) {
      case CompareOp::eq:  cc = 0x94; break;
      case CompareOp::ne:  cc = 0x95; break;
      case CompareOp::lt:  cc = 0x9C; break;
      case CompareOp::le:  cc = 0x9E; break;
      case CompareOp::gt:  cc = 0x9F; break;
      case CompareOp::ge:  cc = 0x9D; break;
      case CompareOp::ult: cc = 0x92; break;
      case CompareOp::ule: cc = 0x96; break;
      case CompareOp::ugt: cc = 0x97; break;
      case CompareOp::uge: cc = 0x93; break;
    }
    out.bytes[out.size++] = 0x0F;
    out.bytes[out.size++] = cc;
    out.bytes[out.size++] = 0xC0; // setcc al
    out.bytes[out.size++] = 0x0F;
    out.bytes[out.size++] = 0xB6;
    out.bytes[out.size++] = 0xC0; // movzx eax, al; canonical i64 0/1
    out.bytes[out.size++] = 0xC3;
    return out;
  }

  // AAPCS64 uses X0/X1 for i64 arguments. SUBS XZR,X0,X1 sets 64-bit
  // flags; CSET writes W0, which zero-extends the canonical result into X0.
  std::uint8_t cond = 0;
  switch (ir.op) {
    case CompareOp::eq:  cond = 0; break;
    case CompareOp::ne:  cond = 1; break;
    case CompareOp::lt:  cond = 11; break;
    case CompareOp::le:  cond = 13; break;
    case CompareOp::gt:  cond = 12; break;
    case CompareOp::ge:  cond = 10; break;
    case CompareOp::ult: cond = 3; break;
    case CompareOp::ule: cond = 9; break;
    case CompareOp::ugt: cond = 8; break;
    case CompareOp::uge: cond = 2; break;
  }
  const std::uint32_t cmp = ir.width == 64 ? 0xEB01001Fu : 0x6B01001Fu;
  const std::uint32_t cset = 0x1A9F07E0u | (static_cast<std::uint32_t>(cond ^ 1u) << 12);
  const std::uint32_t ret = 0xD65F03C0u;
  const std::uint32_t words[] = {cmp, cset, ret};
  for (const std::uint32_t word : words)
    for (unsigned i = 0; i < 4; ++i)
      out.bytes[out.size++] = static_cast<std::uint8_t>(word >> (8 * i));
  return out;
}

} // namespace detail

inline CompareCode encode_compare_cpu(const CompareIR& ir) noexcept {
  return detail::encode_compare(ir);
}

CompareStatus encode_compare_batch_cuda(const CompareIR* records, CompareCode* results,
                                        std::size_t count) noexcept;

} // namespace cxc::gpu_compile

#undef CXC_COMPARE_HD
