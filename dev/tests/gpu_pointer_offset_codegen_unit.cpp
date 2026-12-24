#include "../src/gpu_compile/pointer_offset_codegen.hpp"

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <limits>

using namespace gpu_compile;

static void expect_bytes(const PointerOffsetIR& ir,
                         std::initializer_list<std::uint8_t> bytes) {
  const PointerOffsetCode code = encode_pointer_offset(ir);
  assert(code.status == Status::Ok);
  assert(code.size == bytes.size());
  std::size_t i = 0;
  for (std::uint8_t byte : bytes) assert(code.bytes[i++] == byte);
  for (; i < sizeof(code.bytes); ++i) assert(code.bytes[i] == 0);
}

static void expect_error(const PointerOffsetIR& ir, Status status) {
  const PointerOffsetCode code = encode_pointer_offset(ir);
  assert(code.status == status);
  assert(code.size == 0);
  for (std::uint8_t byte : code.bytes) assert(byte == 0);
}

int main() {
  PointerOffsetIR ir{Target::X86_64, Abi::SysV, 1, 0};
  expect_bytes(ir, {0x48, 0x8D, 0x04, 0x37, 0xC3});
  ir.scale = 2;
  expect_bytes(ir, {0x48, 0x8D, 0x04, 0x77, 0xC3});
  ir.scale = 4;
  expect_bytes(ir, {0x48, 0x8D, 0x04, 0xB7, 0xC3});
  ir.scale = 8;
  expect_bytes(ir, {0x48, 0x8D, 0x04, 0xF7, 0xC3});
  ir.displacement = -128;
  expect_bytes(ir, {0x48, 0x8D, 0x44, 0xF7, 0x80, 0xC3});
  ir.displacement = 127;
  expect_bytes(ir, {0x48, 0x8D, 0x44, 0xF7, 0x7F, 0xC3});
  ir.displacement = -129;
  expect_bytes(ir, {0x48, 0x8D, 0x84, 0xF7, 0x7F, 0xFF, 0xFF, 0xFF, 0xC3});
  ir.displacement = 128;
  expect_bytes(ir, {0x48, 0x8D, 0x84, 0xF7, 0x80, 0x00, 0x00, 0x00, 0xC3});
  ir.displacement = -2147483648LL;
  expect_bytes(ir, {0x48, 0x8D, 0x84, 0xF7, 0x00, 0x00, 0x00, 0x80, 0xC3});
  ir.displacement = 2147483647LL;
  expect_bytes(ir, {0x48, 0x8D, 0x84, 0xF7, 0xFF, 0xFF, 0xFF, 0x7F, 0xC3});
  ir.displacement = -2147483649LL;
  expect_error(ir, Status::InvalidArgument);
  ir.displacement = 2147483648LL;
  expect_error(ir, Status::InvalidArgument);

  ir = {Target::X86_64, Abi::Win64, 1, 0};
  expect_bytes(ir, {0x48, 0x8D, 0x04, 0x11, 0xC3});
  ir.scale = 2;
  expect_bytes(ir, {0x48, 0x8D, 0x04, 0x51, 0xC3});
  ir.scale = 4;
  expect_bytes(ir, {0x48, 0x8D, 0x04, 0x91, 0xC3});
  ir.scale = 8;
  ir.displacement = -1;
  expect_bytes(ir, {0x48, 0x8D, 0x44, 0xD1, 0xFF, 0xC3});

  ir = {Target::AArch64, Abi::AAPCS64, 1, 0};
  expect_bytes(ir, {0x00, 0x00, 0x01, 0x8B, 0xC0, 0x03, 0x5F, 0xD6});
  ir.scale = 2;
  expect_bytes(ir, {0x00, 0x04, 0x01, 0x8B, 0xC0, 0x03, 0x5F, 0xD6});
  ir.scale = 4;
  expect_bytes(ir, {0x00, 0x08, 0x01, 0x8B, 0xC0, 0x03, 0x5F, 0xD6});
  ir.scale = 8;
  expect_bytes(ir, {0x00, 0x0C, 0x01, 0x8B, 0xC0, 0x03, 0x5F, 0xD6});
  ir.displacement = 1;
  expect_bytes(ir, {0x00, 0x0C, 0x01, 0x8B, 0x00, 0x04, 0x00, 0x91,
                    0xC0, 0x03, 0x5F, 0xD6});
  ir.displacement = -4095;
  expect_bytes(ir, {0x00, 0x0C, 0x01, 0x8B, 0x00, 0xFC, 0x3F, 0xD1,
                    0xC0, 0x03, 0x5F, 0xD6});
  ir.displacement = 4096;
  expect_bytes(ir, {0x00, 0x0C, 0x01, 0x8B, 0x00, 0x04, 0x40, 0x91,
                    0xC0, 0x03, 0x5F, 0xD6});
  ir.displacement = -16773120LL;
  expect_bytes(ir, {0x00, 0x0C, 0x01, 0x8B, 0x00, 0xFC, 0x7F, 0xD1,
                    0xC0, 0x03, 0x5F, 0xD6});
  ir.displacement = 16773120LL;
  expect_bytes(ir, {0x00, 0x0C, 0x01, 0x8B, 0x00, 0xFC, 0x7F, 0x91,
                    0xC0, 0x03, 0x5F, 0xD6});
  for (std::int64_t d : {4097LL, -4097LL, 16773121LL, -16773121LL,
                         (std::numeric_limits<long long>::min)(),
                         (std::numeric_limits<long long>::max)()}) {
    ir.displacement = d;
    expect_error(ir, Status::InvalidArgument);
  }

  ir.displacement = 0;
  for (std::uint8_t scale : {0, 3, 16, 255}) {
    ir.scale = scale;
    expect_error(ir, Status::InvalidArgument);
  }
  ir = {Target::AArch64, Abi::SysV, 1, 0};
  expect_error(ir, Status::UnsupportedTargetAbi);
  ir = {Target::X86_64, Abi::AAPCS64, 1, 0};
  expect_error(ir, Status::UnsupportedTargetAbi);
  ir = {static_cast<Target>(255), Abi::SysV, 1, 0};
  expect_error(ir, Status::UnsupportedTargetAbi);
  ir = {Target::X86_64, static_cast<Abi>(255), 1, 0};
  expect_error(ir, Status::UnsupportedTargetAbi);
  return 0;
}
