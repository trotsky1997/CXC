#include "../src/gpu_compile/scalar_store_leaf_codegen.hpp"

#include <cassert>
#include <cstdint>

using gpu_compile::Abi;
using gpu_compile::ScalarStoreLeafIR;
using gpu_compile::ScalarStoreWidth;
using gpu_compile::Target;
using gpu_compile::encode_scalar_store_leaf;

static void test_x86_sysv_i32_zero() {
  const auto c = encode_scalar_store_leaf({Target::X86_64, Abi::SysV, ScalarStoreWidth::I32, 0});
  const std::uint8_t expected[] = {0x40, 0x89, 0x37, 0xC3};
  assert(c.status == gpu_compile::Status::Ok && c.size == sizeof(expected));
  for (unsigned i = 0; i < c.size; ++i) assert(c.bytes[i] == expected[i]);
}

static void test_x86_sysv_i64_disp8() {
  const auto c = encode_scalar_store_leaf({Target::X86_64, Abi::SysV, ScalarStoreWidth::I64, -128});
  const std::uint8_t expected[] = {0x48, 0x89, 0x77, 0x80, 0xC3};
  assert(c.status == gpu_compile::Status::Ok && c.size == sizeof(expected));
  for (unsigned i = 0; i < c.size; ++i) assert(c.bytes[i] == expected[i]);
}

static void test_x86_win64_i64_disp32() {
  const auto c = encode_scalar_store_leaf({Target::X86_64, Abi::Win64, ScalarStoreWidth::I64, 128});
  const std::uint8_t expected[] = {0x48, 0x89, 0x91, 0x80, 0x00, 0x00, 0x00, 0xC3};
  assert(c.status == gpu_compile::Status::Ok && c.size == sizeof(expected));
  for (unsigned i = 0; i < c.size; ++i) assert(c.bytes[i] == expected[i]);
}

static void test_aarch64_i32_zero() {
  const auto c = encode_scalar_store_leaf({Target::AArch64, Abi::AAPCS64, ScalarStoreWidth::I32, 0});
  const std::uint8_t expected[] = {0x01, 0x00, 0x00, 0xB9, 0xC0, 0x03, 0x5F, 0xD6};
  assert(c.status == gpu_compile::Status::Ok && c.size == sizeof(expected));
  for (unsigned i = 0; i < c.size; ++i) assert(c.bytes[i] == expected[i]);
}

static void test_aarch64_i64_adjust() {
  const auto c = encode_scalar_store_leaf({Target::AArch64, Abi::AAPCS64, ScalarStoreWidth::I64, -4096});
  const std::uint8_t expected[] = {0x02, 0x04, 0x40, 0xD1, 0x41, 0x00, 0x00, 0xF9,
                                   0xC0, 0x03, 0x5F, 0xD6};
  assert(c.status == gpu_compile::Status::Ok && c.size == sizeof(expected));
  for (unsigned i = 0; i < c.size; ++i) assert(c.bytes[i] == expected[i]);
}

static void test_unsupported_and_inexact() {
  auto c = encode_scalar_store_leaf({Target::AArch64, Abi::SysV, ScalarStoreWidth::I32, 0});
  assert(c.status == gpu_compile::Status::UnsupportedTargetAbi && c.size == 0);
  c = encode_scalar_store_leaf({Target::X86_64, Abi::SysV, ScalarStoreWidth::I32, 2147483648LL});
  assert(c.status == gpu_compile::Status::InvalidArgument && c.size == 0);
  c = encode_scalar_store_leaf({Target::AArch64, Abi::AAPCS64, ScalarStoreWidth::I32, 4097});
  assert(c.status == gpu_compile::Status::InvalidArgument && c.size == 0);
}

int main() {
  test_x86_sysv_i32_zero();
  test_x86_sysv_i64_disp8();
  test_x86_win64_i64_disp32();
  test_aarch64_i32_zero();
  test_aarch64_i64_adjust();
  test_unsupported_and_inexact();
}
