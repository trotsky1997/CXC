#pragma once

#include "unary_codegen.hpp"

#include <cstddef>
#include <cstdint>

#if defined(__CUDACC__)
#define CXC_INTEGER_ABS_HD __host__ __device__
#else
#define CXC_INTEGER_ABS_HD
#endif

namespace cxc::gpu_compile {

enum class IntegerAbsOp : std::uint8_t { abs };

// Signed scalar absolute value, evaluated modulo 2^width.
// INT_MIN therefore retains its original bit pattern.
struct IntegerAbsIR {
  UnaryTarget target{};
  UnaryAbi abi{};
  IntegerAbsOp op{IntegerAbsOp::abs};
  std::uint8_t width{32};
};

struct IntegerAbsCode {
  std::uint8_t bytes[16]{};
  std::uint8_t size{};
  UnaryStatus status{UnaryStatus::ok};
};

namespace detail {

CXC_INTEGER_ABS_HD inline IntegerAbsCode encode_integer_abs(const IntegerAbsIR& ir) noexcept {
  IntegerAbsCode out{};
  const bool x86 = ir.target == UnaryTarget::x86_64 &&
                   (ir.abi == UnaryAbi::sysv || ir.abi == UnaryAbi::win64);
  const bool arm = ir.target == UnaryTarget::aarch64 && ir.abi == UnaryAbi::aapcs64;
  if (!x86 && !arm) {
    out.status = UnaryStatus::unsupported_target_abi;
    return out;
  }
  if ((ir.width != 32 && ir.width != 64) || ir.op != IntegerAbsOp::abs) {
    out.status = UnaryStatus::unsupported_operation;
    return out;
  }

  const bool wide = ir.width == 64;
  if (x86) {
    // MOV EAX/RAX, EDI/RDI (SysV) or ECX/RCX (Win64).
    if (wide) out.bytes[out.size++] = 0x48;
    out.bytes[out.size++] = 0x89;
    out.bytes[out.size++] = ir.abi == UnaryAbi::sysv ? 0xF8 : 0xC8;

    // CDQ/CQO produces an all-zero or all-one sign mask in EDX/RDX.
    if (wide) out.bytes[out.size++] = 0x48;
    out.bytes[out.size++] = 0x99;

    // XOR EAX/RAX, EDX/RDX.
    if (wide) out.bytes[out.size++] = 0x48;
    out.bytes[out.size++] = 0x31;
    out.bytes[out.size++] = 0xD0;

    // SUB EAX/RAX, EDX/RDX. Arithmetic wraps at the register width.
    if (wide) out.bytes[out.size++] = 0x48;
    out.bytes[out.size++] = 0x29;
    out.bytes[out.size++] = 0xD0;
    out.bytes[out.size++] = 0xC3; // RET
    return out;
  }

  // AAPCS64 passes and returns the scalar in W0/X0.
  // CMP W0/X0, #0 (SUBS WZR/XZR, W0/X0, #0).
  // CSNEG W0/X0, W0/X0, W0/X0, PL selects the original value
  // when the sign flag is clear and its wrapping negation otherwise.
  const std::uint32_t cmp = wide ? 0xF100001Fu : 0x7100001Fu;
  const std::uint32_t csneg = wide ? 0xDA805400u : 0x5A805400u;
  const std::uint32_t ret = 0xD65F03C0u;
  for (unsigned i = 0; i < 4; ++i)
    out.bytes[out.size++] = static_cast<std::uint8_t>(cmp >> (8 * i));
  for (unsigned i = 0; i < 4; ++i)
    out.bytes[out.size++] = static_cast<std::uint8_t>(csneg >> (8 * i));
  for (unsigned i = 0; i < 4; ++i)
    out.bytes[out.size++] = static_cast<std::uint8_t>(ret >> (8 * i));
  return out;
}

} // namespace detail

// Emits a complete native leaf, including RET. AArch64 words are little-endian.
// On failure size is zero and status identifies the invalid record.
inline IntegerAbsCode encode_integer_abs_cpu(const IntegerAbsIR& ir) noexcept {
  return detail::encode_integer_abs(ir);
}

// Host arrays of value-owned records. An empty batch succeeds, including with
// null pointers. Record errors are reported in results; the return status
// describes the CUDA batch operation itself.
UnaryStatus encode_integer_abs_batch_cuda(const IntegerAbsIR* records,
                                         IntegerAbsCode* results,
                                         std::size_t count) noexcept;

} // namespace cxc::gpu_compile

#undef CXC_INTEGER_ABS_HD
