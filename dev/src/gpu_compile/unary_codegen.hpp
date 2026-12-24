#pragma once

#include <cstddef>
#include <cstdint>

#if defined(__CUDACC__)
#define CXC_UNARY_HD __host__ __device__
#else
#define CXC_UNARY_HD
#endif

namespace cxc::gpu_compile {

enum class UnaryTarget : std::uint8_t { x86_64, aarch64 };
enum class UnaryAbi : std::uint8_t { sysv, win64, aapcs64 };
enum class UnaryOp : std::uint8_t { neg, bit_not, shl, lshr, ashr };
enum class UnaryStatus : std::uint8_t {
  ok, unsupported_target_abi, unsupported_operation, invalid_shift,
  invalid_argument, cuda_failure
};

// Value-owned description of a 32- or 64-bit integer leaf(integer).
// Signedness is selected by the operation: ashr sign extends, lshr does not.
// immediate must be zero for neg and bit_not, and 0..width-1 for shifts.
struct UnaryIR {
  UnaryTarget target{};
  UnaryAbi abi{};
  UnaryOp op{};
  std::int32_t immediate{};
  // Keep omitted widths compatible with the original 32-bit record.
  std::uint8_t width{32};
};

struct UnaryCode {
  std::uint8_t bytes[16]{};
  std::uint8_t size{};
  UnaryStatus status{UnaryStatus::ok};
};

namespace detail {

CXC_UNARY_HD inline UnaryCode encode_unary(const UnaryIR& ir) noexcept {
  UnaryCode out{};
  const bool x86 = ir.target == UnaryTarget::x86_64 &&
                   (ir.abi == UnaryAbi::sysv || ir.abi == UnaryAbi::win64);
  const bool arm = ir.target == UnaryTarget::aarch64 && ir.abi == UnaryAbi::aapcs64;
  if (!x86 && !arm) {
    out.status = UnaryStatus::unsupported_target_abi;
    return out;
  }

  const bool unary = ir.op == UnaryOp::neg || ir.op == UnaryOp::bit_not;
  const bool shift = ir.op == UnaryOp::shl || ir.op == UnaryOp::lshr || ir.op == UnaryOp::ashr;
  if ((!unary && !shift) || (ir.width != 32 && ir.width != 64)) {
    out.status = UnaryStatus::unsupported_operation;
    return out;
  }
  if ((unary && ir.immediate != 0) ||
      (shift && (ir.immediate < 0 || ir.immediate >= ir.width))) {
    out.status = UnaryStatus::invalid_shift;
    return out;
  }

  if (x86) {
    // Capture the first integer argument in EAX/RAX. Each 64-bit
    // instruction needs its own REX.W prefix.
    if (ir.width == 64) out.bytes[out.size++] = 0x48;
    out.bytes[out.size++] = 0x89;
    out.bytes[out.size++] = ir.abi == UnaryAbi::sysv ? 0xF8 : 0xC8;
    if (ir.width == 64) out.bytes[out.size++] = 0x48;
    if (unary) {
      out.bytes[out.size++] = 0xF7;
      out.bytes[out.size++] = ir.op == UnaryOp::neg ? 0xD8 : 0xD0;
    } else {
      out.bytes[out.size++] = 0xC1;
      // Group 2: /4 shl, /5 shr, /7 sar, with EAX/RAX as destination.
      out.bytes[out.size++] = ir.op == UnaryOp::shl ? 0xE0 :
                              ir.op == UnaryOp::lshr ? 0xE8 : 0xF8;
      out.bytes[out.size++] = static_cast<std::uint8_t>(ir.immediate);
    }
    out.bytes[out.size++] = 0xC3;
    return out;
  }

  // AAPCS64 passes and returns a scalar integer in W0/X0.
  // NEG is SUB from WZR/XZR; MVN is ORN from WZR/XZR.
  const bool wide = ir.width == 64;
  std::uint32_t word = 0;
  if (unary) {
    word = ir.op == UnaryOp::neg ? 0x4B0003E0u : 0x2A2003E0u;
    if (wide) word |= 0x80000000u;
  } else {
    // LSL/LSR are UBFM aliases; ASR is an SBFM alias. The source and
    // destination register fields are both zero. Counts were checked
    // above, so a 32-bit count of 32 or a 64-bit count of 64 is not masked.
    const auto count = static_cast<unsigned>(ir.immediate);
    const unsigned mask = ir.width - 1u;
    const unsigned rotate = ir.op == UnaryOp::shl ? (0u - count) & mask : count;
    const unsigned end = ir.op == UnaryOp::shl ? mask - count : mask;
    word = ir.op == UnaryOp::ashr ? (wide ? 0x93400000u : 0x13000000u)
                                 : (wide ? 0xD3400000u : 0x53000000u);
    word |= (rotate << 16) | (end << 10);
  }
  const std::uint32_t ret = 0xD65F03C0u;
  for (unsigned i = 0; i < 4; ++i)
    out.bytes[out.size++] = static_cast<std::uint8_t>(word >> (8 * i));
  for (unsigned i = 0; i < 4; ++i)
    out.bytes[out.size++] = static_cast<std::uint8_t>(ret >> (8 * i));
  return out;
}

} // namespace detail

// Encodes bytes only. The returned storage is owned by the caller.
inline UnaryCode encode_unary_cpu(const UnaryIR& ir) noexcept {
  return detail::encode_unary(ir);
}

// Host arrays of value-owned records. Per-record errors are stored in results.
// The return status describes the batch transfer and execution of the encoder.
UnaryStatus encode_unary_batch_cuda(const UnaryIR* records, UnaryCode* results,
                                    std::size_t count) noexcept;

} // namespace cxc::gpu_compile

#undef CXC_UNARY_HD
