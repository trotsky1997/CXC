#include "../src/gpu_compile/scalar_load_leaf_codegen.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <limits>

namespace {
using namespace gpu_compile;

int failures = 0;

void check(bool condition, const char* name) {
  if (!condition) {
    std::fprintf(stderr, "FAIL: %s\n", name);
    ++failures;
  }
}

template<std::size_t N>
void expect_bytes(const ScalarLoadLeafIR& ir, const std::uint8_t (&expected)[N],
                  const char* name) {
  const ScalarLoadLeafCode code = encode_scalar_load_leaf(ir);
  check(code.status == Status::Ok, name);
  check(code.size == N, name);
  if (code.status != Status::Ok || code.size != N) return;
  for (std::size_t i = 0; i < N; ++i) check(code.bytes[i] == expected[i], name);
}

void expect_error(const ScalarLoadLeafIR& ir, Status status, const char* name) {
  const ScalarLoadLeafCode code = encode_scalar_load_leaf(ir);
  check(code.status == status && code.size == 0, name);
}

void x86_tests() {
  const Target x = Target::X86_64;
  const std::uint8_t sys32[] = {0x8B, 0x07, 0xC3};
  const std::uint8_t win32[] = {0x8B, 0x01, 0xC3};
  const std::uint8_t sys64[] = {0x48, 0x8B, 0x07, 0xC3};
  const std::uint8_t win64[] = {0x48, 0x8B, 0x01, 0xC3};
  expect_bytes({x, Abi::SysV, 32, 0}, sys32, "sysv i32 zero");
  expect_bytes({x, Abi::Win64, 32, 0}, win32, "win64 i32 zero");
  expect_bytes({x, Abi::SysV, 64, 0}, sys64, "sysv i64 zero");
  expect_bytes({x, Abi::Win64, 64, 0}, win64, "win64 i64 zero");

  const std::uint8_t neg8[] = {0x48, 0x8B, 0x47, 0x80, 0xC3};
  const std::uint8_t pos8[] = {0x8B, 0x41, 0x7F, 0xC3};
  const std::uint8_t neg32[] = {0x8B, 0x87, 0x7F, 0xFF, 0xFF, 0xFF, 0xC3};
  const std::uint8_t pos32[] = {0x48, 0x8B, 0x81, 0x80, 0x00, 0x00, 0x00, 0xC3};
  const std::uint8_t min32[] = {0x8B, 0x87, 0x00, 0x00, 0x00, 0x80, 0xC3};
  const std::uint8_t max32[] = {0x8B, 0x81, 0xFF, 0xFF, 0xFF, 0x7F, 0xC3};
  expect_bytes({x, Abi::SysV, 64, -128}, neg8, "disp8 minimum");
  expect_bytes({x, Abi::Win64, 32, 127}, pos8, "disp8 maximum");
  expect_bytes({x, Abi::SysV, 32, -129}, neg32, "negative disp32");
  expect_bytes({x, Abi::Win64, 64, 128}, pos32, "positive disp32");
  expect_bytes({x, Abi::SysV, 32, -2147483648LL}, min32, "disp32 minimum");
  expect_bytes({x, Abi::Win64, 32, 2147483647LL}, max32, "disp32 maximum");
  expect_error({x, Abi::SysV, 32, -2147483649LL}, Status::InvalidArgument, "disp32 underflow");
  expect_error({x, Abi::Win64, 64, 2147483648LL}, Status::InvalidArgument, "disp32 overflow");
}

void arm_tests() {
  const Target a = Target::AArch64;
  const std::uint8_t zero32[] = {0x00, 0x00, 0x40, 0xB9, 0xC0, 0x03, 0x5F, 0xD6};
  const std::uint8_t zero64[] = {0x00, 0x00, 0x40, 0xF9, 0xC0, 0x03, 0x5F, 0xD6};
  const std::uint8_t scaled32[] = {0x00, 0x04, 0x40, 0xB9, 0xC0, 0x03, 0x5F, 0xD6};
  const std::uint8_t scaled64[] = {0x00, 0x08, 0x40, 0xF9, 0xC0, 0x03, 0x5F, 0xD6};
  const std::uint8_t negative[] = {0x00, 0xF0, 0x5F, 0xF8, 0xC0, 0x03, 0x5F, 0xD6};
  const std::uint8_t unaligned[] = {0x00, 0x10, 0x40, 0xB8, 0xC0, 0x03, 0x5F, 0xD6};
  const std::uint8_t min9[] = {0x00, 0x00, 0x50, 0xB8, 0xC0, 0x03, 0x5F, 0xD6};
  const std::uint8_t max9[] = {0x00, 0xF0, 0x4F, 0xF8, 0xC0, 0x03, 0x5F, 0xD6};
  const std::uint8_t max32[] = {0x00, 0xFC, 0x7F, 0xB9, 0xC0, 0x03, 0x5F, 0xD6};
  const std::uint8_t max64[] = {0x00, 0xFC, 0x7F, 0xF9, 0xC0, 0x03, 0x5F, 0xD6};
  expect_bytes({a, Abi::AAPCS64, 32, 0}, zero32, "arm i32 zero");
  expect_bytes({a, Abi::AAPCS64, 64, 0}, zero64, "arm i64 zero");
  expect_bytes({a, Abi::AAPCS64, 32, 4}, scaled32, "arm scaled i32");
  expect_bytes({a, Abi::AAPCS64, 64, 16}, scaled64, "arm scaled i64");
  expect_bytes({a, Abi::AAPCS64, 64, -1}, negative, "arm negative byte");
  expect_bytes({a, Abi::AAPCS64, 32, 1}, unaligned, "arm unscaled positive");
  expect_bytes({a, Abi::AAPCS64, 32, -256}, min9, "arm signed9 minimum");
  expect_bytes({a, Abi::AAPCS64, 64, 255}, max9, "arm signed9 maximum");
  expect_bytes({a, Abi::AAPCS64, 32, 16380}, max32, "arm scaled32 maximum");
  expect_bytes({a, Abi::AAPCS64, 64, 32760}, max64, "arm scaled64 maximum");
  expect_error({a, Abi::AAPCS64, 32, -257}, Status::InvalidArgument, "arm signed9 underflow");
  expect_error({a, Abi::AAPCS64, 32, 257}, Status::InvalidArgument, "arm unencodable unscaled");
  expect_error({a, Abi::AAPCS64, 32, 16384}, Status::InvalidArgument, "arm scaled32 overflow");
  expect_error({a, Abi::AAPCS64, 64, 32768}, Status::InvalidArgument, "arm scaled64 overflow");
  expect_error({a, Abi::AAPCS64, 64, 32759}, Status::InvalidArgument, "arm large unaligned");
}

void rejection_tests() {
  expect_error({Target::X86_64, Abi::AAPCS64, 32, 0}, Status::UnsupportedTargetAbi, "x86 wrong ABI");
  expect_error({Target::AArch64, Abi::SysV, 64, 0}, Status::UnsupportedTargetAbi, "arm wrong ABI");
  expect_error({static_cast<Target>(255), Abi::SysV, 32, 0}, Status::UnsupportedTargetAbi, "unknown target");
  expect_error({Target::X86_64, static_cast<Abi>(255), 32, 0}, Status::UnsupportedTargetAbi, "unknown ABI");
  const std::uint8_t widths[] = {0, 1, 8, 16, 31, 33, 63, 65, 128, 255};
  for (std::uint8_t width : widths) {
    expect_error({Target::X86_64, Abi::SysV, width, 0}, Status::UnsupportedOperation, "x86 width");
    expect_error({Target::AArch64, Abi::AAPCS64, width, 0}, Status::UnsupportedOperation, "arm width");
  }
  const auto lo = std::numeric_limits<std::int64_t>::min();
  const auto hi = std::numeric_limits<std::int64_t>::max();
  expect_error({Target::X86_64, Abi::Win64, 64, lo}, Status::InvalidArgument, "x86 extreme negative");
  expect_error({Target::X86_64, Abi::SysV, 32, hi}, Status::InvalidArgument, "x86 extreme positive");
  expect_error({Target::AArch64, Abi::AAPCS64, 64, lo}, Status::InvalidArgument, "arm extreme negative");
  expect_error({Target::AArch64, Abi::AAPCS64, 32, hi}, Status::InvalidArgument, "arm extreme positive");
}

void ownership_test() {
  ScalarLoadLeafCode first = encode_scalar_load_leaf({Target::X86_64, Abi::SysV, 32, 0});
  ScalarLoadLeafCode copy = first;
  first.bytes[0] = 0;
  check(copy.status == Status::Ok && copy.size == 3 && copy.bytes[0] == 0x8B,
        "encoded bytes owned by value");
}

} // namespace

int main() {
  x86_tests();
  arm_tests();
  rejection_tests();
  ownership_test();
  return failures == 0 ? 0 : 1;
}
