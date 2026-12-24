#include "../src/gpu_compile/identity_codegen.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <initializer_list>

namespace {

using namespace gpu_compile;

int failures = 0;

void expect_code(const IdentityIR& ir, std::initializer_list<std::uint8_t> bytes) {
  const IdentityCode code = encode_identity(ir);
  bool ok = code.status == Status::Ok && code.size == bytes.size();
  if (ok) {
    std::size_t i = 0;
    for (const auto byte : bytes) {
      if (code.bytes[i++] != byte) ok = false;
    }
    for (; i < sizeof(code.bytes); ++i)
      if (code.bytes[i] != 0) ok = false;
  }
  if (!ok) {
    std::fprintf(stderr, "identity encoding failed: target=%u abi=%u scalar=%u count=%u index=%u\n",
                 static_cast<unsigned>(ir.target), static_cast<unsigned>(ir.abi),
                 static_cast<unsigned>(ir.scalar), static_cast<unsigned>(ir.argument_count),
                 static_cast<unsigned>(ir.argument_index));
    ++failures;
  }
}

void expect_error(const IdentityIR& ir, Status expected) {
  const IdentityCode code = encode_identity(ir);
  bool ok = code.status == expected && code.size == 0;
  for (const auto byte : code.bytes)
    if (byte != 0) ok = false;
  if (!ok) {
    std::fprintf(stderr, "identity error handling failed: target=%u abi=%u scalar=%u count=%u index=%u\n",
                 static_cast<unsigned>(ir.target), static_cast<unsigned>(ir.abi),
                 static_cast<unsigned>(ir.scalar), static_cast<unsigned>(ir.argument_count),
                 static_cast<unsigned>(ir.argument_index));
    ++failures;
  }
}

void test_x86_integer() {
  for (const auto abi : {Abi::SysV, Abi::Win64}) {
    for (const auto scalar : {IdentityScalar::I32, IdentityScalar::I64}) {
      for (std::uint8_t count = 1; count <= 3; ++count) {
        for (std::uint8_t index = 0; index < count; ++index) {
          const IdentityIR ir{Target::X86_64, abi, scalar, count, index};
          if (index == 0) {
            if (scalar == IdentityScalar::I32) {
              if (abi == Abi::SysV) expect_code(ir, {0x89, 0xF8, 0xC3});
              else expect_code(ir, {0x89, 0xC8, 0xC3});
            } else {
              if (abi == Abi::SysV) expect_code(ir, {0x48, 0x89, 0xF8, 0xC3});
              else expect_code(ir, {0x48, 0x89, 0xC8, 0xC3});
            }
          } else if (abi == Abi::SysV) {
            if (scalar == IdentityScalar::I32) {
              if (index == 1) expect_code(ir, {0x89, 0xF0, 0xC3});
              else expect_code(ir, {0x89, 0xD0, 0xC3});
            } else {
              if (index == 1) expect_code(ir, {0x48, 0x89, 0xF0, 0xC3});
              else expect_code(ir, {0x48, 0x89, 0xD0, 0xC3});
            }
          } else {
            if (scalar == IdentityScalar::I32) {
              if (index == 1) expect_code(ir, {0x89, 0xD0, 0xC3});
              else expect_code(ir, {0x44, 0x89, 0xC0, 0xC3});
            } else {
              if (index == 1) expect_code(ir, {0x48, 0x89, 0xD0, 0xC3});
              else expect_code(ir, {0x4C, 0x89, 0xC0, 0xC3});
            }
          }
        }
      }
    }
  }
}

void test_x86_float() {
  for (const auto abi : {Abi::SysV, Abi::Win64}) {
    for (const auto scalar : {IdentityScalar::F32, IdentityScalar::F64}) {
      for (std::uint8_t count = 1; count <= 3; ++count) {
        for (std::uint8_t index = 0; index < count; ++index) {
          const IdentityIR ir{Target::X86_64, abi, scalar, count, index};
          if (index == 0) {
            expect_code(ir, {0xC3});
          } else if (scalar == IdentityScalar::F32) {
            if (index == 1) expect_code(ir, {0xF3, 0x0F, 0x10, 0xC1, 0xC3});
            else expect_code(ir, {0xF3, 0x0F, 0x10, 0xC2, 0xC3});
          } else {
            if (index == 1) expect_code(ir, {0xF2, 0x0F, 0x10, 0xC1, 0xC3});
            else expect_code(ir, {0xF2, 0x0F, 0x10, 0xC2, 0xC3});
          }
        }
      }
    }
  }
}

void test_arm() {
  for (const auto scalar : {IdentityScalar::I32, IdentityScalar::I64,
                            IdentityScalar::F32, IdentityScalar::F64}) {
    for (std::uint8_t count = 1; count <= 3; ++count) {
      for (std::uint8_t index = 0; index < count; ++index) {
        const IdentityIR ir{Target::AArch64, Abi::AAPCS64, scalar, count, index};
        if (index == 0) {
          expect_code(ir, {0xC0, 0x03, 0x5F, 0xD6});
        } else if (scalar == IdentityScalar::I32) {
          if (index == 1) expect_code(ir, {0xE0, 0x03, 0x01, 0x2A, 0xC0, 0x03, 0x5F, 0xD6});
          else expect_code(ir, {0xE0, 0x03, 0x02, 0x2A, 0xC0, 0x03, 0x5F, 0xD6});
        } else if (scalar == IdentityScalar::I64) {
          if (index == 1) expect_code(ir, {0xE0, 0x03, 0x01, 0xAA, 0xC0, 0x03, 0x5F, 0xD6});
          else expect_code(ir, {0xE0, 0x03, 0x02, 0xAA, 0xC0, 0x03, 0x5F, 0xD6});
        } else if (scalar == IdentityScalar::F32) {
          if (index == 1) expect_code(ir, {0x20, 0x40, 0x20, 0x1E, 0xC0, 0x03, 0x5F, 0xD6});
          else expect_code(ir, {0x40, 0x40, 0x20, 0x1E, 0xC0, 0x03, 0x5F, 0xD6});
        } else {
          if (index == 1) expect_code(ir, {0x20, 0x40, 0x60, 0x1E, 0xC0, 0x03, 0x5F, 0xD6});
          else expect_code(ir, {0x40, 0x40, 0x60, 0x1E, 0xC0, 0x03, 0x5F, 0xD6});
        }
      }
    }
  }
}

void test_unsupported() {
  IdentityIR ir{};
  ir.abi = Abi::AAPCS64;
  expect_error(ir, Status::UnsupportedTargetAbi);
  ir.target = Target::AArch64;
  ir.abi = Abi::SysV;
  expect_error(ir, Status::UnsupportedTargetAbi);
  ir.abi = Abi::Win64;
  expect_error(ir, Status::UnsupportedTargetAbi);
  ir.target = static_cast<Target>(255);
  ir.abi = Abi::AAPCS64;
  expect_error(ir, Status::UnsupportedTargetAbi);
  ir = IdentityIR{};
  ir.abi = static_cast<Abi>(255);
  expect_error(ir, Status::UnsupportedTargetAbi);
  ir = IdentityIR{};
  ir.scalar = static_cast<IdentityScalar>(255);
  expect_error(ir, Status::UnsupportedOperation);
  ir = IdentityIR{};
  ir.argument_count = 0;
  expect_error(ir, Status::InvalidArgument);
  ir.argument_count = 4;
  expect_error(ir, Status::InvalidArgument);
  ir.argument_count = 1;
  ir.argument_index = 1;
  expect_error(ir, Status::InvalidArgument);
  ir.argument_count = 3;
  ir.argument_index = 3;
  expect_error(ir, Status::InvalidArgument);
  ir.argument_index = 255;
  expect_error(ir, Status::InvalidArgument);
}

} // namespace

int main() {
  test_x86_integer();
  test_x86_float();
  test_arm();
  test_unsupported();
  return failures == 0 ? 0 : 1;
}
