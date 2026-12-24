#pragma once

#include <cstddef>
#include <cstdint>

#if defined(__CUDACC__)
#define GPU_CODEGEN_HD __host__ __device__
#else
#define GPU_CODEGEN_HD
#endif

namespace gpu_compile {

enum class BinaryOp : std::uint8_t { Add, Sub, And, Or, Xor, Mul, Shl, Shr, UShr };
enum class Target : std::uint8_t { X86_64, AArch64 };
enum class Abi : std::uint8_t { SysV, Win64, AAPCS64 };
enum class Status : std::uint8_t {
  Ok,
  UnsupportedTargetAbi,
  UnsupportedOperation,
  InvalidArgument,
  CudaFailure
};

// IR describes a two-parameter integer leaf. Width is either 32 or 64 bits.
struct IR {
  Target target;
  Abi abi;
  BinaryOp op;
  std::uint8_t width = 32;
};

struct Code {
  Status status;
  std::uint8_t size;
  std::uint8_t bytes[16];
};

GPU_CODEGEN_HD inline Code encode(const IR& ir) {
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
  if (ir.op != BinaryOp::Add && ir.op != BinaryOp::Sub &&
      ir.op != BinaryOp::And && ir.op != BinaryOp::Or &&
      ir.op != BinaryOp::Xor && ir.op != BinaryOp::Mul &&
      ir.op != BinaryOp::Shl && ir.op != BinaryOp::Shr && ir.op != BinaryOp::UShr) {
    out.status = Status::UnsupportedOperation;
    return out;
  }

  const bool wide = ir.width == 64;
  if (x86) {
    // Preserve the first argument in the return register, then operate with
    // the second argument. SysV uses RDI/RSI; Win64 uses RCX/RDX.
    if (wide) out.bytes[out.size++] = 0x48; // REX.W
    out.bytes[out.size++] = 0x89;
    out.bytes[out.size++] = ir.abi == Abi::SysV ? 0xF8 : 0xC8;
    if(ir.op==BinaryOp::Shl || ir.op==BinaryOp::Shr || ir.op==BinaryOp::UShr) {
      // Move the second argument to ECX after preserving the first. Variable
      // register shifts take their count from CL on x86-64.
      out.bytes[out.size++]=0x89;
      out.bytes[out.size++]=ir.abi==Abi::SysV?0xF1:0xD1;
      if(wide) out.bytes[out.size++]=0x48;
      out.bytes[out.size++]=0xD3;
      out.bytes[out.size++]=ir.op==BinaryOp::Shl?0xE0:ir.op==BinaryOp::Shr?0xF8:0xE8;
      out.bytes[out.size++]=0xC3;
      return out;
    }
    if (wide) out.bytes[out.size++] = 0x48; // REX.W
    std::uint8_t opcode = 0;
    switch (ir.op) {
      case BinaryOp::Add: opcode = 0x01; break;
      case BinaryOp::Sub: opcode = 0x29; break;
      case BinaryOp::And: opcode = 0x21; break;
      case BinaryOp::Or:  opcode = 0x09; break;
      case BinaryOp::Xor: opcode = 0x31; break;
      case BinaryOp::Mul: out.bytes[out.size++] = 0x0F; opcode = 0xAF; break;
      case BinaryOp::Shl: case BinaryOp::Shr: case BinaryOp::UShr: break;
    }
    out.bytes[out.size++] = opcode;
    // IMUL's ModR/M places the destination in the reg field. The
    // low 32 or 64 bits are the same for signed and unsigned multiplication.
    if(ir.op==BinaryOp::Mul) out.bytes[out.size++]=ir.abi==Abi::SysV?0xC6:0xC2;
    else out.bytes[out.size++]=ir.abi==Abi::SysV?0xF0:0xD0;
    out.bytes[out.size++] = 0xC3;
    return out;
  }

  // AAPCS64: use W0/W1 for 32-bit operations and X0/X1 for 64-bit.
  std::uint32_t word = 0;
  switch (ir.op) {
    case BinaryOp::Add: word = wide ? 0x8B010000u : 0x0B010000u; break;
    case BinaryOp::Sub: word = wide ? 0xCB010000u : 0x4B010000u; break;
    case BinaryOp::And: word = wide ? 0x8A010000u : 0x0A010000u; break;
    case BinaryOp::Or:  word = wide ? 0xAA010000u : 0x2A010000u; break;
    case BinaryOp::Xor: word = wide ? 0xCA010000u : 0x4A010000u; break;
    case BinaryOp::Mul: word = wide ? 0x9B017C00u : 0x1B017C00u; break;
    case BinaryOp::Shl: word = wide ? 0x9AC12000u : 0x1AC12000u; break;
    case BinaryOp::Shr: word = wide ? 0x9AC12800u : 0x1AC12800u; break;
    case BinaryOp::UShr: word = wide ? 0x9AC12400u : 0x1AC12400u; break;
  }
  for (unsigned i = 0; i < 4; ++i)
    out.bytes[out.size++] = static_cast<std::uint8_t>(word >> (8 * i));
  out.bytes[out.size++] = 0xC0;
  out.bytes[out.size++] = 0x03;
  out.bytes[out.size++] = 0x5F;
  out.bytes[out.size++] = 0xD6;
  return out;
}

// CUDA implementation copies the same IR records to a device encoder kernel.
Status encode_batch_cuda(const IR* records, Code* results, std::size_t count);

} // namespace gpu_compile

#undef GPU_CODEGEN_HD
