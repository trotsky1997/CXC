#pragma once

#include "binary_codegen.hpp"

#include <cstddef>
#include <cstdint>

#if defined(__CUDACC__)
#define GPU_FLOAT_COMPARE_CODEGEN_HD __host__ __device__
#else
#define GPU_FLOAT_COMPARE_CODEGEN_HD
#endif

namespace gpu_compile {

enum class FloatCompareOp : std::uint8_t { Eq, Ne, Lt, Le, Gt, Ge };
enum class FloatCompareResult : std::uint8_t { I32, I64 };

// Compares two scalar F32 or F64 arguments and returns canonical integer 0/1.
struct FloatCompareIR {
  Target target{};
  Abi abi{};
  FloatCompareOp op{};
  std::uint8_t width = 32;
  FloatCompareResult result = FloatCompareResult::I32;
};

// The generated code includes its return instruction. Errors have size zero.
struct FloatCompareCode {
  Status status;
  std::uint8_t size;
  std::uint8_t bytes[32];
};

GPU_FLOAT_COMPARE_CODEGEN_HD inline FloatCompareCode
encode_float_compare(const FloatCompareIR& ir) noexcept {
  FloatCompareCode out{Status::Ok, 0, {0}};
  const bool x86 = ir.target == Target::X86_64 &&
                   (ir.abi == Abi::SysV || ir.abi == Abi::Win64);
  const bool arm = ir.target == Target::AArch64 && ir.abi == Abi::AAPCS64;
  if (!x86 && !arm) {
    out.status = Status::UnsupportedTargetAbi;
    return out;
  }
  if (ir.width != 32 && ir.width != 64) {
    out.status = Status::UnsupportedOperation;
    return out;
  }
  if (ir.op != FloatCompareOp::Eq && ir.op != FloatCompareOp::Ne &&
      ir.op != FloatCompareOp::Lt && ir.op != FloatCompareOp::Le &&
      ir.op != FloatCompareOp::Gt && ir.op != FloatCompareOp::Ge) {
    out.status = Status::UnsupportedOperation;
    return out;
  }
  if (ir.result != FloatCompareResult::I32 && ir.result != FloatCompareResult::I64) {
    out.status = Status::UnsupportedOperation;
    return out;
  }

  if (x86) {
    // UCOMISS/UCOMISD xmm0,xmm1 sets ZF/PF/CF for equality, unordered,
    // and less-than. Both x86 ABIs pass scalar FP args in XMM0/XMM1.
    out.bytes[out.size++] = ir.width == 32 ? 0x0F : 0x66;
    if (ir.width == 64) out.bytes[out.size++] = 0x0F;
    out.bytes[out.size++] = 0x2E;
    out.bytes[out.size++] = 0xC1;

    // A second condition uses DL. Combining with PF explicitly excludes NaN
    // for the ordered predicates; NE deliberately includes unordered values.
    std::uint8_t primary = 0;
    std::uint8_t secondary = 0;
    bool combine = false;
    bool use_or = false;
    switch (ir.op) {
      case FloatCompareOp::Eq: primary = 0x94; secondary = 0x9B; combine = true; break; // E and NP
      case FloatCompareOp::Ne: primary = 0x95; secondary = 0x9A; combine = true; use_or = true; break; // NE or P
      case FloatCompareOp::Lt: primary = 0x92; secondary = 0x9B; combine = true; break; // B and NP
      case FloatCompareOp::Le: primary = 0x96; secondary = 0x9B; combine = true; break; // BE and NP
      case FloatCompareOp::Gt: primary = 0x97; break; // A is false for unordered
      case FloatCompareOp::Ge: primary = 0x93; break; // AE is false for unordered
    }
    out.bytes[out.size++] = 0x0F;
    out.bytes[out.size++] = primary;
    out.bytes[out.size++] = 0xC0; // setcc al
    if (combine) {
      out.bytes[out.size++] = 0x0F;
      out.bytes[out.size++] = secondary;
      out.bytes[out.size++] = 0xC2; // setcc dl
      out.bytes[out.size++] = use_or ? 0x08 : 0x20; // or al,dl / and al,dl
      out.bytes[out.size++] = 0xD0;
    }
    out.bytes[out.size++] = 0x0F;
    out.bytes[out.size++] = 0xB6;
    out.bytes[out.size++] = 0xC0; // movzx eax,al; zero extends for I32 and I64
    out.bytes[out.size++] = 0xC3;
    return out;
  }

  // AAPCS64 passes S0/S1 or D0/D1. FCMP sets NZCV; EQ/NE, MI (ordered
  // less), LS (ordered <=), GT, and GE implement the requested semantics.
  std::uint8_t condition = 0;
  switch (ir.op) {
    case FloatCompareOp::Eq: condition = 0; break;  // EQ
    case FloatCompareOp::Ne: condition = 1; break;  // NE includes unordered
    case FloatCompareOp::Lt: condition = 4; break;  // MI
    case FloatCompareOp::Le: condition = 9; break;  // LS
    case FloatCompareOp::Gt: condition = 12; break; // GT
    case FloatCompareOp::Ge: condition = 10; break; // GE
  }
  std::uint32_t fcmp = ir.width == 32 ? 0x1E212000u : 0x1E612000u;
  const std::uint32_t cset = 0x1A9F07E0u |
      (static_cast<std::uint32_t>(condition ^ 1u) << 12);
  const std::uint32_t ret = 0xD65F03C0u;
  const std::uint32_t words[] = {fcmp, cset, ret};
  for (const std::uint32_t word : words)
    for (unsigned i = 0; i < 4; ++i)
      out.bytes[out.size++] = static_cast<std::uint8_t>(word >> (8 * i));
  return out;
}

inline FloatCompareCode encode_float_compare_cpu(const FloatCompareIR& ir) noexcept {
  return encode_float_compare(ir);
}

// Host arrays of count records. Per-record encoding errors are in each result;
// the returned status reports only batch transport or CUDA execution failure.
Status encode_float_compare_batch_cuda(const FloatCompareIR* records,
                                       FloatCompareCode* results,
                                       std::size_t count) noexcept;

} // namespace gpu_compile

#undef GPU_FLOAT_COMPARE_CODEGEN_HD
