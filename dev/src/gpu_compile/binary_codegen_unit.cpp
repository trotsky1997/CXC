#include "binary_codegen.hpp"

#include <cassert>
#include <cstdint>

using namespace gpu_compile;

static void expect(const IR& ir, const std::uint8_t* bytes, std::uint8_t size) {
  const Code code = encode(ir);
  assert(code.status == Status::Ok);
  assert(code.size == size);
  for (std::uint8_t i = 0; i < size; ++i) assert(code.bytes[i] == bytes[i]);
}

int main() {
  constexpr std::uint8_t sysv_add[] = {0x89, 0xF8, 0x01, 0xF0, 0xC3};
  constexpr std::uint8_t sysv_sub[] = {0x89, 0xF8, 0x29, 0xF0, 0xC3};
  constexpr std::uint8_t sysv_and[] = {0x89, 0xF8, 0x21, 0xF0, 0xC3};
  constexpr std::uint8_t sysv_or[]  = {0x89, 0xF8, 0x09, 0xF0, 0xC3};
  constexpr std::uint8_t sysv_xor[] = {0x89, 0xF8, 0x31, 0xF0, 0xC3};
  constexpr std::uint8_t win_add[] = {0x89, 0xC8, 0x01, 0xD0, 0xC3};
  constexpr std::uint8_t win_sub[] = {0x89, 0xC8, 0x29, 0xD0, 0xC3};
  constexpr std::uint8_t win_and[] = {0x89, 0xC8, 0x21, 0xD0, 0xC3};
  constexpr std::uint8_t win_or[]  = {0x89, 0xC8, 0x09, 0xD0, 0xC3};
  constexpr std::uint8_t win_xor[] = {0x89, 0xC8, 0x31, 0xD0, 0xC3};
  constexpr std::uint8_t arm_add[] = {0x00, 0x00, 0x01, 0x0B, 0xC0, 0x03, 0x5F, 0xD6};
  constexpr std::uint8_t arm_sub[] = {0x00, 0x00, 0x01, 0x4B, 0xC0, 0x03, 0x5F, 0xD6};
  constexpr std::uint8_t arm_and[] = {0x00, 0x00, 0x01, 0x0A, 0xC0, 0x03, 0x5F, 0xD6};
  constexpr std::uint8_t arm_or[]  = {0x00, 0x00, 0x01, 0x2A, 0xC0, 0x03, 0x5F, 0xD6};
  constexpr std::uint8_t arm_xor[] = {0x00, 0x00, 0x01, 0x4A, 0xC0, 0x03, 0x5F, 0xD6};

  constexpr std::uint8_t sysv_mul[] = {0x89,0xF8,0x0F,0xAF,0xC6,0xC3};
  constexpr std::uint8_t win_mul[] = {0x89,0xC8,0x0F,0xAF,0xC2,0xC3};
  constexpr std::uint8_t arm_mul[] = {0x00,0x7C,0x01,0x1B,0xC0,0x03,0x5F,0xD6};
  expect({Target::X86_64,Abi::SysV,BinaryOp::Mul},sysv_mul,sizeof(sysv_mul));
  expect({Target::X86_64,Abi::Win64,BinaryOp::Mul},win_mul,sizeof(win_mul));
  expect({Target::AArch64,Abi::AAPCS64,BinaryOp::Mul},arm_mul,sizeof(arm_mul));

  expect({Target::X86_64, Abi::SysV, BinaryOp::Add}, sysv_add, sizeof(sysv_add));
  expect({Target::X86_64, Abi::SysV, BinaryOp::Sub}, sysv_sub, sizeof(sysv_sub));
  expect({Target::X86_64, Abi::SysV, BinaryOp::And}, sysv_and, sizeof(sysv_and));
  expect({Target::X86_64, Abi::SysV, BinaryOp::Or}, sysv_or, sizeof(sysv_or));
  expect({Target::X86_64, Abi::SysV, BinaryOp::Xor}, sysv_xor, sizeof(sysv_xor));
  expect({Target::X86_64, Abi::Win64, BinaryOp::Add}, win_add, sizeof(win_add));
  expect({Target::X86_64, Abi::Win64, BinaryOp::Sub}, win_sub, sizeof(win_sub));
  expect({Target::X86_64, Abi::Win64, BinaryOp::And}, win_and, sizeof(win_and));
  expect({Target::X86_64, Abi::Win64, BinaryOp::Or}, win_or, sizeof(win_or));
  expect({Target::X86_64, Abi::Win64, BinaryOp::Xor}, win_xor, sizeof(win_xor));
  expect({Target::AArch64, Abi::AAPCS64, BinaryOp::Add}, arm_add, sizeof(arm_add));
  expect({Target::AArch64, Abi::AAPCS64, BinaryOp::Sub}, arm_sub, sizeof(arm_sub));
  expect({Target::AArch64, Abi::AAPCS64, BinaryOp::And}, arm_and, sizeof(arm_and));
  expect({Target::AArch64, Abi::AAPCS64, BinaryOp::Or}, arm_or, sizeof(arm_or));
  expect({Target::AArch64, Abi::AAPCS64, BinaryOp::Xor}, arm_xor, sizeof(arm_xor));

  const Code bad_abi = encode({Target::AArch64, Abi::SysV, BinaryOp::Add});
  assert(bad_abi.status == Status::UnsupportedTargetAbi && bad_abi.size == 0);
  const Code bad_target = encode({static_cast<Target>(99), Abi::SysV, BinaryOp::Add});
  assert(bad_target.status == Status::UnsupportedTargetAbi && bad_target.size == 0);
  const Code bad_op = encode({Target::X86_64, Abi::SysV, static_cast<BinaryOp>(99)});
  assert(bad_op.status == Status::UnsupportedOperation && bad_op.size == 0);
  assert(encode_batch_cuda(nullptr, nullptr, 0) == Status::Ok);
  assert(encode_batch_cuda(nullptr, nullptr, 1) == Status::InvalidArgument);
  return 0;
}
