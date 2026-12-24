#include "../src/gpu_compile/compound_integer_leaf.hpp"

#include <cassert>
#include <cstdint>

namespace {

void expect(const gpu_compile::Code& code, gpu_compile::Status status,
            const std::uint8_t* bytes, std::uint8_t size) {
  assert(code.status == status);
  assert(code.size == size);
  for (std::uint8_t i = 0; i < size; ++i) assert(code.bytes[i] == bytes[i]);
}

} // namespace

int main() {
  using namespace gpu_compile;

  // x86-64 SysV: (arg0 + arg1) XOR arg0, 32-bit.
  const std::uint8_t sysv32[] = {
      0x89, 0xF8, 0x01, 0xF0, 0x31, 0xF8, 0xC3};
  CompoundIntegerLeafIR ir{};
  ir.first = BinaryOp::Add;
  ir.second = BinaryOp::Xor;
  ir.second_source = CompoundIntegerSource::Argument0;
  expect(encode_compound_integer_leaf_cpu(ir), Status::Ok, sysv32, sizeof(sysv32));

  // Win64: (arg0 * arg1) + arg1, 64-bit.
  const std::uint8_t win64[] = {
      0x48, 0x89, 0xC8, 0x48, 0x0F, 0xAF, 0xC2,
      0x48, 0x01, 0xD0, 0xC3};
  ir.target = Target::X86_64;
  ir.abi = Abi::Win64;
  ir.width = 64;
  ir.first = BinaryOp::Mul;
  ir.second = BinaryOp::Add;
  ir.second_source = CompoundIntegerSource::Argument1;
  expect(encode_compound_integer_leaf_cpu(ir), Status::Ok, win64, sizeof(win64));

  // AArch64: (arg0 + arg1) XOR arg0, 32-bit.
  const std::uint8_t arm32[] = {
      0xE9, 0x03, 0x00, 0x2A, // mov w9, w0
      0x00, 0x00, 0x01, 0x0B, // add w0, w0, w1
      0x00, 0x00, 0x09, 0x4A, // eor w0, w0, w9
      0xC0, 0x03, 0x5F, 0xD6};
  ir.target = Target::AArch64;
  ir.abi = Abi::AAPCS64;
  ir.width = 32;
  ir.first = BinaryOp::Add;
  ir.second = BinaryOp::Xor;
  ir.second_source = CompoundIntegerSource::Argument0;
  expect(encode_compound_integer_leaf_cpu(ir), Status::Ok, arm32, sizeof(arm32));

  ir.width = 16;
  const Code bad_width = encode_compound_integer_leaf_cpu(ir);
  assert(bad_width.status == Status::UnsupportedOperation && bad_width.size == 0);
  ir.width = 32;
  ir.second = BinaryOp::Shl;
  const Code bad_operation = encode_compound_integer_leaf_cpu(ir);
  assert(bad_operation.status == Status::UnsupportedOperation && bad_operation.size == 0);
  ir.target = Target::AArch64;
  ir.abi = Abi::Win64;
  ir.second = BinaryOp::Add;
  const Code bad_abi = encode_compound_integer_leaf_cpu(ir);
  assert(bad_abi.status == Status::UnsupportedTargetAbi && bad_abi.size == 0);
#if defined(CXC_GPU_CUDA)
  assert(encode_compound_integer_leaf_batch_cuda(nullptr, nullptr, 0) == Status::Ok);
#endif
  return 0;
}
