#include "../src/gpu_compile/rotate_codegen.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <initializer_list>

namespace {

using namespace gpu_compile;

void require(bool condition, const char* message) {
  if (!condition) {
    std::fprintf(stderr, "%s\n", message);
    std::abort();
  }
}

void expect_bytes(const RotateIR& ir, std::initializer_list<std::uint8_t> expected) {
  const RotateCode code = encode_rotate(ir);
  require(code.status == RotateStatus::Ok, "unexpected encoding status");
  require(code.size == expected.size(), "unexpected code size");
  std::size_t i = 0;
  for (const auto byte : expected) {
    if (code.bytes[i] != byte) {
      std::fprintf(stderr, "byte %zu: got %02x, expected %02x\n", i,
                   static_cast<unsigned>(code.bytes[i]), static_cast<unsigned>(byte));
      std::abort();
    }
    ++i;
  }
}

void expect_error(const RotateIR& ir, RotateStatus status) {
  const RotateCode code = encode_rotate(ir);
  require(code.status == status, "unexpected error status");
  require(code.size == 0, "error emitted code");
}

void test_x86() {
  using T = RotateTarget;
  using A = RotateAbi;
  using O = RotateOp;
  expect_bytes({T::X86_64, A::SysV, O::Rol, 32, 1},
               {0x89, 0xF8, 0xD1, 0xC0, 0xC3});
  expect_bytes({T::X86_64, A::SysV, O::Ror, 32, 31},
               {0x89, 0xF8, 0xC1, 0xC8, 0x1F, 0xC3});
  expect_bytes({T::X86_64, A::Win64, O::Rol, 32, 0},
               {0x89, 0xC8, 0xC1, 0xC0, 0x00, 0xC3});
  expect_bytes({T::X86_64, A::Win64, O::Ror, 32, 1},
               {0x89, 0xC8, 0xD1, 0xC8, 0xC3});
  expect_bytes({T::X86_64, A::SysV, O::Rol, 64, 63},
               {0x48, 0x89, 0xF8, 0x48, 0xC1, 0xC0, 0x3F, 0xC3});
  expect_bytes({T::X86_64, A::SysV, O::Ror, 64, 1},
               {0x48, 0x89, 0xF8, 0x48, 0xD1, 0xC8, 0xC3});
  expect_bytes({T::X86_64, A::Win64, O::Rol, 64, 1},
               {0x48, 0x89, 0xC8, 0x48, 0xD1, 0xC0, 0xC3});
  expect_bytes({T::X86_64, A::Win64, O::Ror, 64, 32},
               {0x48, 0x89, 0xC8, 0x48, 0xC1, 0xC8, 0x20, 0xC3});
}

void test_aarch64() {
  using T = RotateTarget;
  using A = RotateAbi;
  using O = RotateOp;
  expect_bytes({T::AArch64, A::AAPCS64, O::Ror, 32, 0},
               {0x00, 0x00, 0x80, 0x13, 0xC0, 0x03, 0x5F, 0xD6});
  expect_bytes({T::AArch64, A::AAPCS64, O::Ror, 32, 1},
               {0x00, 0x04, 0x80, 0x13, 0xC0, 0x03, 0x5F, 0xD6});
  expect_bytes({T::AArch64, A::AAPCS64, O::Ror, 32, 31},
               {0x00, 0x7C, 0x80, 0x13, 0xC0, 0x03, 0x5F, 0xD6});
  expect_bytes({T::AArch64, A::AAPCS64, O::Rol, 32, 1},
               {0x00, 0x7C, 0x80, 0x13, 0xC0, 0x03, 0x5F, 0xD6});
  expect_bytes({T::AArch64, A::AAPCS64, O::Rol, 32, 31},
               {0x00, 0x04, 0x80, 0x13, 0xC0, 0x03, 0x5F, 0xD6});
  expect_bytes({T::AArch64, A::AAPCS64, O::Rol, 64, 0},
               {0x00, 0x00, 0xC0, 0x93, 0xC0, 0x03, 0x5F, 0xD6});
  expect_bytes({T::AArch64, A::AAPCS64, O::Ror, 64, 63},
               {0x00, 0xFC, 0xC0, 0x93, 0xC0, 0x03, 0x5F, 0xD6});
  expect_bytes({T::AArch64, A::AAPCS64, O::Rol, 64, 1},
               {0x00, 0xFC, 0xC0, 0x93, 0xC0, 0x03, 0x5F, 0xD6});
  expect_bytes({T::AArch64, A::AAPCS64, O::Ror, 64, 32},
               {0x00, 0x80, 0xC0, 0x93, 0xC0, 0x03, 0x5F, 0xD6});
}

void test_errors() {
  using T = RotateTarget;
  using A = RotateAbi;
  using O = RotateOp;
  using S = RotateStatus;
  expect_error({T::X86_64, A::AAPCS64, O::Rol, 32, 0}, S::UnsupportedTargetAbi);
  expect_error({T::AArch64, A::SysV, O::Ror, 64, 0}, S::UnsupportedTargetAbi);
  expect_error({T::AArch64, A::Win64, O::Ror, 64, 0}, S::UnsupportedTargetAbi);
  expect_error({static_cast<T>(255), A::SysV, O::Rol, 32, 0}, S::UnsupportedTargetAbi);
  expect_error({T::X86_64, static_cast<A>(255), O::Rol, 32, 0}, S::UnsupportedTargetAbi);
  expect_error({T::X86_64, A::SysV, O::Rol, 16, 0}, S::UnsupportedOperation);
  expect_error({T::AArch64, A::AAPCS64, O::Ror, 0, 0}, S::UnsupportedOperation);
  expect_error({T::X86_64, A::Win64, static_cast<O>(255), 32, 0}, S::UnsupportedOperation);
  expect_error({T::X86_64, A::SysV, O::Rol, 32, 32}, S::InvalidArgument);
  expect_error({T::AArch64, A::AAPCS64, O::Ror, 64, 64}, S::InvalidArgument);
  expect_error({T::AArch64, A::AAPCS64, O::Rol, 32, 255}, S::InvalidArgument);
}

} // namespace

int main() {
  test_x86();
  test_aarch64();
  test_errors();
  return 0;
}
