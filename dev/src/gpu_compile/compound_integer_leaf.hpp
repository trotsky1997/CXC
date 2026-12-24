#pragma once

#include "binary_codegen.hpp"

#include <cstddef>
#include <cstdint>

#if defined(__CUDACC__)
#define GPU_COMPOUND_INTEGER_LEAF_HD __host__ __device__
#else
#define GPU_COMPOUND_INTEGER_LEAF_HD
#endif

namespace gpu_compile {

// Computes (arg0 op1 arg1) op2 source, modulo 2^width. The first operation
// always uses the two explicit function arguments. The second operation uses
// its result as the left operand and the selected original argument as the
// right operand. This deliberately excludes immediates, shifts, and any
// implicit or memory operands.
enum class CompoundIntegerSource : std::uint8_t { Argument0, Argument1 };

struct CompoundIntegerLeafIR {
  Target target = Target::X86_64;
  Abi abi = Abi::SysV;
  BinaryOp first = BinaryOp::Add;
  BinaryOp second = BinaryOp::Add;
  CompoundIntegerSource second_source = CompoundIntegerSource::Argument1;
  std::uint8_t width = 32;
};

// Successful encodings include a return instruction. On failure size is zero.
// Code's 16-byte capacity is sufficient for every supported two-operation
// encoding on the supported ABIs.
GPU_COMPOUND_INTEGER_LEAF_HD inline Code encode_compound_integer_leaf(
    const CompoundIntegerLeafIR& ir) noexcept {
  Code out{Status::Ok, 0, {0}};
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
  const auto valid_op = [](BinaryOp op) {
    return op == BinaryOp::Add || op == BinaryOp::Sub ||
           op == BinaryOp::And || op == BinaryOp::Or ||
           op == BinaryOp::Xor || op == BinaryOp::Mul;
  };
  if (!valid_op(ir.first) || !valid_op(ir.second) ||
      (ir.second_source != CompoundIntegerSource::Argument0 &&
       ir.second_source != CompoundIntegerSource::Argument1)) {
    out.status = Status::UnsupportedOperation;
    return out;
  }

  const bool wide = ir.width == 64;
  if (x86) {
    const bool win = ir.abi == Abi::Win64;
    // Move arg0 into the return register. The selected source remains in its
    // ABI argument register throughout both operations.
    if (wide) out.bytes[out.size++] = 0x48;
    out.bytes[out.size++] = 0x89;
    out.bytes[out.size++] = win ? 0xC8 : 0xF8; // rax <- rcx / rdi

    const auto emit_x86_op = [&](BinaryOp op, CompoundIntegerSource source) {
      // r/m is the accumulator; reg names arg1 (rdx/rsi), except arg0
      // (rcx/rdi), which is emitted with the corresponding ModR/M form.
      const std::uint8_t source_modrm = source == CompoundIntegerSource::Argument1
          ? (win ? 0xD0 : 0xF0) : (win ? 0xC8 : 0xF8);
      if (op == BinaryOp::Mul) {
        if (wide) out.bytes[out.size++] = 0x48;
        out.bytes[out.size++] = 0x0F;
        out.bytes[out.size++] = 0xAF;
        // IMUL uses reg=destination and r/m=source.
        out.bytes[out.size++] = source == CompoundIntegerSource::Argument1
            ? (win ? 0xC2 : 0xC6) : (win ? 0xC1 : 0xC7);
      } else {
        if (wide) out.bytes[out.size++] = 0x48;
        std::uint8_t opcode = 0;
        switch (op) {
          case BinaryOp::Add: opcode = 0x01; break;
          case BinaryOp::Sub: opcode = 0x29; break;
          case BinaryOp::And: opcode = 0x21; break;
          case BinaryOp::Or:  opcode = 0x09; break;
          case BinaryOp::Xor: opcode = 0x31; break;
          default: break;
        }
        out.bytes[out.size++] = opcode;
        out.bytes[out.size++] = source_modrm;
      }
    };
    emit_x86_op(ir.first, CompoundIntegerSource::Argument1);
    emit_x86_op(ir.second, ir.second_source);
    out.bytes[out.size++] = 0xC3;
    return out;
  }

  // AAPCS64 uses W0/X0 as the accumulator, W1/X1 for arg1, and W0/X0
  // remains the original arg0 only until the first instruction. Preserve
  // arg0 in W9/X9 for the allowed second-source choice.
  const std::uint32_t mov_arg0 = wide ? 0xAA0003E9u : 0x2A0003E9u; // mov x9, x0
  const auto emit_word = [&](std::uint32_t word) {
    for (unsigned i = 0; i < 4; ++i)
      out.bytes[out.size++] = static_cast<std::uint8_t>(word >> (8 * i));
  };
  emit_word(mov_arg0);
  const auto arm_op_word = [&](BinaryOp op, CompoundIntegerSource source) {
    const std::uint32_t rhs = source == CompoundIntegerSource::Argument1 ? 1u : 9u;
    switch (op) {
      case BinaryOp::Add: return (wide ? 0x8B000000u : 0x0B000000u) | (rhs << 16);
      case BinaryOp::Sub: return (wide ? 0xCB000000u : 0x4B000000u) | (rhs << 16);
      case BinaryOp::And: return (wide ? 0x8A000000u : 0x0A000000u) | (rhs << 16);
      case BinaryOp::Or:  return (wide ? 0xAA000000u : 0x2A000000u) | (rhs << 16);
      case BinaryOp::Xor: return (wide ? 0xCA000000u : 0x4A000000u) | (rhs << 16);
      case BinaryOp::Mul: return (wide ? 0x9B007C00u : 0x1B007C00u) | (rhs << 16);
      default: return 0u;
    }
  };
  // W9/X9 holds original arg0; start accumulator from it. The operation
  // encodings write W0/X0 and read its old value as the left operand.
  emit_word(arm_op_word(ir.first, CompoundIntegerSource::Argument1));
  emit_word(arm_op_word(ir.second, ir.second_source));
  emit_word(0xD65F03C0u);
  return out;
}

inline Code encode_compound_integer_leaf_cpu(
    const CompoundIntegerLeafIR& ir) noexcept {
  return encode_compound_integer_leaf(ir);
}

// Empty batches succeed even if both pointers are null. Nonempty arrays are
// caller-owned host buffers; the CUDA implementation copies records/results.
Status encode_compound_integer_leaf_batch_cuda(
    const CompoundIntegerLeafIR* records, Code* results,
    std::size_t count) noexcept;

} // namespace gpu_compile

#undef GPU_COMPOUND_INTEGER_LEAF_HD
