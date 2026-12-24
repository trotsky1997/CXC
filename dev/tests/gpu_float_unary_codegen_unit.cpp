#include "../src/gpu_compile/float_unary_codegen.hpp"

#include <cassert>
#include <cstdint>

using namespace gpu_compile;

int main() {
  const Target targets[] = {Target::X86_64, Target::AArch64};
  const Abi abis[] = {Abi::SysV, Abi::AAPCS64};
  const FloatUnaryOp ops[] = {FloatUnaryOp::Negate, FloatUnaryOp::Absolute};
  const std::uint8_t widths[] = {32, 64};

  for (unsigned target_index = 0; target_index < 2; ++target_index) {
    const Target target = targets[target_index];
    const Abi abi = abis[target_index];
    for (FloatUnaryOp op : ops) {
      for (std::uint8_t width : widths) {
        const Code code = encode_float_unary_cpu({target, abi, op, width});
        assert(code.status == Status::Ok);
        if (target == Target::X86_64) {
          const bool wide=width==64;
          assert(code.size==(wide?16:13));
          const unsigned offset=wide?5:4;
          assert(code.bytes[offset+(wide?1:0)]==0x0F);
          assert(code.bytes[offset+(wide?2:1)]==0xBA);
          assert(code.bytes[offset+(wide?3:2)]==(op==FloatUnaryOp::Negate?0xF8:0xF0));
          assert(code.bytes[offset+(wide?4:3)]==(wide?63:31));
          assert(code.bytes[code.size-1]==0xC3);
        } else {
          assert(code.size == 8);
          const std::uint32_t word = static_cast<std::uint32_t>(code.bytes[0]) |
              (static_cast<std::uint32_t>(code.bytes[1]) << 8) |
              (static_cast<std::uint32_t>(code.bytes[2]) << 16) |
              (static_cast<std::uint32_t>(code.bytes[3]) << 24);
          const std::uint32_t expected_base = op == FloatUnaryOp::Negate
              ? 0x1E214000u : 0x1E20C000u;
          assert(word == (expected_base | (width == 64 ? 0x00400000u : 0u)));
          assert(code.bytes[4] == 0xC0 && code.bytes[5] == 0x03);
          assert(code.bytes[6] == 0x5F && code.bytes[7] == 0xD6);
        }
      }
    }
  }

  const Code bad_width = encode_float_unary_cpu(
      {Target::X86_64, Abi::SysV, FloatUnaryOp::Negate, 16});
  assert(bad_width.status == Status::UnsupportedOperation && bad_width.size == 0);
  const Code bad_op = encode_float_unary_cpu(
      {Target::AArch64, Abi::AAPCS64, static_cast<FloatUnaryOp>(255), 32});
  assert(bad_op.status == Status::UnsupportedOperation && bad_op.size == 0);
  const Code bad_abi = encode_float_unary_cpu(
      {Target::X86_64, Abi::AAPCS64, FloatUnaryOp::Absolute, 32});
  assert(bad_abi.status == Status::UnsupportedTargetAbi && bad_abi.size == 0);

  return 0;
}
