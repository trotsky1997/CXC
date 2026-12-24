#include "../src/gpu_compile/shift_const_codegen.hpp"

#include <cassert>
#include <cstdint>

namespace {
using namespace gpu_compile;

void expect(const ShiftConstIR& ir, const std::uint8_t* bytes, std::uint8_t size) {
  const ShiftConstCode code = encode_shift_const(ir);
  assert(code.status == ShiftConstStatus::Ok);
  assert(code.size == size);
  for (std::uint8_t i = 0; i < size; ++i) assert(code.bytes[i] == bytes[i]);
}

void x86_encodings() {
  const std::uint8_t shl1_32[] = {0x89, 0xF8, 0xD1, 0xE0, 0xC3};
  expect({ShiftConstTarget::X86_64, ShiftConstAbi::SysV, ShiftConstOp::Shl, 32, 1}, shl1_32, sizeof(shl1_32));
  const std::uint8_t shr7_32[] = {0x89, 0xC8, 0xC1, 0xE8, 0x07, 0xC3};
  expect({ShiftConstTarget::X86_64, ShiftConstAbi::Win64, ShiftConstOp::UShr, 32, 7}, shr7_32, sizeof(shr7_32));
  const std::uint8_t asr64[] = {0x48, 0x89, 0xF8, 0x48, 0xC1, 0xF8, 0x3F, 0xC3};
  expect({ShiftConstTarget::X86_64, ShiftConstAbi::SysV, ShiftConstOp::Shr, 64, 63}, asr64, sizeof(asr64));
  const std::uint8_t shl64[] = {0x48, 0x89, 0xC8, 0x48, 0xD1, 0xE0, 0xC3};
  expect({ShiftConstTarget::X86_64, ShiftConstAbi::Win64, ShiftConstOp::Shl, 64, 1}, shl64, sizeof(shl64));
}

void aarch64_encodings() {
  const std::uint8_t lsl32[] = {0x00, 0x78, 0x1F, 0x53, 0xC0, 0x03, 0x5F, 0xD6};
  expect({ShiftConstTarget::AArch64, ShiftConstAbi::AAPCS64, ShiftConstOp::Shl, 32, 1}, lsl32, sizeof(lsl32));
  const std::uint8_t lsr64[] = {0x00, 0xFC, 0x7F, 0xD3, 0xC0, 0x03, 0x5F, 0xD6};
  expect({ShiftConstTarget::AArch64, ShiftConstAbi::AAPCS64, ShiftConstOp::UShr, 64, 63}, lsr64, sizeof(lsr64));
  const std::uint8_t asr32[] = {0xE0, 0x03, 0x00, 0x2A, 0xC0, 0x03, 0x5F, 0xD6};
  expect({ShiftConstTarget::AArch64, ShiftConstAbi::AAPCS64, ShiftConstOp::Shr, 32, 0}, asr32, sizeof(asr32));
}

void invalid_inputs() {
  ShiftConstCode code = encode_shift_const({ShiftConstTarget::X86_64, ShiftConstAbi::SysV, ShiftConstOp::Shl, 32, 32});
  assert(code.status == ShiftConstStatus::InvalidArgument && code.size == 0);
  code = encode_shift_const({ShiftConstTarget::AArch64, ShiftConstAbi::SysV, ShiftConstOp::Shl, 64, 0});
  assert(code.status == ShiftConstStatus::UnsupportedTargetAbi && code.size == 0);
  code = encode_shift_const({ShiftConstTarget::X86_64, ShiftConstAbi::SysV, ShiftConstOp::Shl, 16, 0});
  assert(code.status == ShiftConstStatus::UnsupportedOperation && code.size == 0);
}

} // namespace

int main() {
  x86_encodings();
  aarch64_encodings();
  invalid_inputs();
  return 0;
}
