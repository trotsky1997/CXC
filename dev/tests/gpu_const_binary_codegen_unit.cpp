#include "../src/gpu_compile/const_binary_codegen.hpp"

#include <cstdint>
#include <cstdio>
#include <cstdlib>

namespace {

using gpu_compile::ConstBinaryAbi;
using gpu_compile::ConstBinaryCode;
using gpu_compile::ConstBinaryIR;
using gpu_compile::ConstBinaryOp;
using gpu_compile::ConstBinaryStatus;
using gpu_compile::ConstBinaryTarget;

void expect(const ConstBinaryIR& ir, const std::uint8_t* bytes, std::uint8_t size) {
  const ConstBinaryCode code = gpu_compile::encode_const_binary(ir);
  if (code.status != ConstBinaryStatus::Ok || code.size != size) std::abort();
  for (unsigned i = 0; i < size; ++i) if (code.bytes[i] != bytes[i]) std::abort();
}

void x86_small(ConstBinaryAbi abi) {
  const std::uint8_t expected[] = {0x89,static_cast<std::uint8_t>(abi==ConstBinaryAbi::SysV?0xF8:0xC8),0xB9,0x07,0x00,0x00,0x00,0x01,0xC8,0xC3};
  expect({ConstBinaryTarget::X86_64, abi, ConstBinaryOp::Add, 32, 7}, expected, sizeof(expected));
}

void x86_large(ConstBinaryAbi abi) {
  const std::uint8_t expected[] = {0x48,0x89,static_cast<std::uint8_t>(abi==ConstBinaryAbi::SysV?0xF8:0xC8),0x48,0xB9,0x08,0x07,0x06,0x05,0x04,0x03,0x02,0x01,
                                   0x48,0x31,0xC8,0xC3};
  expect({ConstBinaryTarget::X86_64, abi, ConstBinaryOp::Xor, 64, 0x0102030405060708ull},
         expected, sizeof(expected));
}

void arm_small() {
  const std::uint8_t expected[] = {0xE9,0x00,0x80,0x52, 0x00,0x00,0x09,0x0B,
                                   0xC0,0x03,0x5F,0xD6};
  expect({ConstBinaryTarget::AArch64, ConstBinaryAbi::AAPCS64, ConstBinaryOp::Add, 32, 7},
         expected, sizeof(expected));
}

void arm_large() {
  const std::uint8_t expected[] = {0x09,0xE1,0x80,0xD2, 0xC9,0xA0,0xA0,0xF2,
                                   0x89,0x60,0xC0,0xF2, 0x49,0x20,0xE0,0xF2,
                                   0x00,0x00,0x09,0xCA, 0xC0,0x03,0x5F,0xD6};
  expect({ConstBinaryTarget::AArch64, ConstBinaryAbi::AAPCS64, ConstBinaryOp::Xor, 64,
          0x0102030405060708ull}, expected, sizeof(expected));
}

} // namespace

int main() {
  x86_small(ConstBinaryAbi::SysV);
  x86_small(ConstBinaryAbi::Win64);
  x86_large(ConstBinaryAbi::SysV);
  x86_large(ConstBinaryAbi::Win64);
  arm_small();
  arm_large();
  return 0;
}
