#include "../src/gpu_compile/unary_codegen.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>

using namespace cxc::gpu_compile;

namespace {

struct Fixture {
  UnaryIR ir;
  std::uint8_t size;
  std::uint8_t bytes[16];
};

// Literal instruction bytes, including argument capture and return.
constexpr Fixture fixtures[] = {
  {{UnaryTarget::x86_64, UnaryAbi::sysv, UnaryOp::neg, 0}, 5, {0x89,0xF8,0xF7,0xD8,0xC3}},
  {{UnaryTarget::x86_64, UnaryAbi::sysv, UnaryOp::bit_not, 0}, 5, {0x89,0xF8,0xF7,0xD0,0xC3}},
  {{UnaryTarget::x86_64, UnaryAbi::win64, UnaryOp::neg, 0}, 5, {0x89,0xC8,0xF7,0xD8,0xC3}},
  {{UnaryTarget::x86_64, UnaryAbi::win64, UnaryOp::bit_not, 0}, 5, {0x89,0xC8,0xF7,0xD0,0xC3}},
  {{UnaryTarget::x86_64, UnaryAbi::sysv, UnaryOp::shl, 0}, 6, {0x89,0xF8,0xC1,0xE0,0x00,0xC3}},
  {{UnaryTarget::x86_64, UnaryAbi::sysv, UnaryOp::shl, 31}, 6, {0x89,0xF8,0xC1,0xE0,0x1F,0xC3}},
  {{UnaryTarget::x86_64, UnaryAbi::sysv, UnaryOp::lshr, 0}, 6, {0x89,0xF8,0xC1,0xE8,0x00,0xC3}},
  {{UnaryTarget::x86_64, UnaryAbi::sysv, UnaryOp::lshr, 31}, 6, {0x89,0xF8,0xC1,0xE8,0x1F,0xC3}},
  {{UnaryTarget::x86_64, UnaryAbi::sysv, UnaryOp::ashr, 0}, 6, {0x89,0xF8,0xC1,0xF8,0x00,0xC3}},
  {{UnaryTarget::x86_64, UnaryAbi::sysv, UnaryOp::ashr, 31}, 6, {0x89,0xF8,0xC1,0xF8,0x1F,0xC3}},
  {{UnaryTarget::x86_64, UnaryAbi::win64, UnaryOp::shl, 0}, 6, {0x89,0xC8,0xC1,0xE0,0x00,0xC3}},
  {{UnaryTarget::x86_64, UnaryAbi::win64, UnaryOp::shl, 31}, 6, {0x89,0xC8,0xC1,0xE0,0x1F,0xC3}},
  {{UnaryTarget::x86_64, UnaryAbi::win64, UnaryOp::lshr, 0}, 6, {0x89,0xC8,0xC1,0xE8,0x00,0xC3}},
  {{UnaryTarget::x86_64, UnaryAbi::win64, UnaryOp::lshr, 31}, 6, {0x89,0xC8,0xC1,0xE8,0x1F,0xC3}},
  {{UnaryTarget::x86_64, UnaryAbi::win64, UnaryOp::ashr, 0}, 6, {0x89,0xC8,0xC1,0xF8,0x00,0xC3}},
  {{UnaryTarget::x86_64, UnaryAbi::win64, UnaryOp::ashr, 31}, 6, {0x89,0xC8,0xC1,0xF8,0x1F,0xC3}},
  {{UnaryTarget::aarch64, UnaryAbi::aapcs64, UnaryOp::neg, 0}, 8,
   {0xE0,0x03,0x00,0x4B,0xC0,0x03,0x5F,0xD6}},
  {{UnaryTarget::aarch64, UnaryAbi::aapcs64, UnaryOp::bit_not, 0}, 8,
   {0xE0,0x03,0x20,0x2A,0xC0,0x03,0x5F,0xD6}},
  {{UnaryTarget::aarch64, UnaryAbi::aapcs64, UnaryOp::shl, 0}, 8,
   {0x00,0x7C,0x00,0x53,0xC0,0x03,0x5F,0xD6}},
  {{UnaryTarget::aarch64, UnaryAbi::aapcs64, UnaryOp::shl, 31}, 8,
   {0x00,0x00,0x01,0x53,0xC0,0x03,0x5F,0xD6}},
  {{UnaryTarget::aarch64, UnaryAbi::aapcs64, UnaryOp::lshr, 31}, 8,
   {0x00,0x7C,0x1F,0x53,0xC0,0x03,0x5F,0xD6}},
  {{UnaryTarget::aarch64, UnaryAbi::aapcs64, UnaryOp::ashr, 31}, 8,
   {0x00,0x7C,0x1F,0x13,0xC0,0x03,0x5F,0xD6}}
};

bool expect_error(UnaryIR ir, UnaryStatus status) {
  const UnaryCode code = encode_unary_cpu(ir);
  return code.status == status && code.size == 0;
}

} // namespace

int main() {
  for (std::size_t i = 0; i < sizeof(fixtures) / sizeof(fixtures[0]); ++i) {
    const UnaryCode code = encode_unary_cpu(fixtures[i].ir);
    if (code.status != UnaryStatus::ok || code.size != fixtures[i].size) {
      std::fprintf(stderr, "fixture %zu: status or size mismatch\n", i);
      return 1;
    }
    for (unsigned b = 0; b < code.size; ++b) {
      if (code.bytes[b] != fixtures[i].bytes[b]) {
        std::fprintf(stderr, "fixture %zu: byte %u mismatch\n", i, b);
        return 1;
      }
    }
  }

  const UnaryIR x86{UnaryTarget::x86_64, UnaryAbi::sysv, UnaryOp::shl, -1};
  UnaryIR bad = x86;
  if (!expect_error(bad, UnaryStatus::invalid_shift)) return 1;
  bad.immediate = 32;
  if (!expect_error(bad, UnaryStatus::invalid_shift)) return 1;
  bad.op = UnaryOp::neg;
  if (!expect_error(bad, UnaryStatus::invalid_shift)) return 1;
  bad.immediate = 0;
  bad.abi = UnaryAbi::aapcs64;
  if (!expect_error(bad, UnaryStatus::unsupported_target_abi)) return 1;
  bad.target = UnaryTarget::aarch64;
  bad.op = UnaryOp::shl;
  bad.width = 16;
  if (!expect_error(bad, UnaryStatus::unsupported_operation)) return 1;
  bad.target = static_cast<UnaryTarget>(255);
  if (!expect_error(bad, UnaryStatus::unsupported_target_abi)) return 1;
  bad = x86;
  bad.immediate = 0;
  bad.op = static_cast<UnaryOp>(255);
  if (!expect_error(bad, UnaryStatus::unsupported_operation)) return 1;
  return 0;
}
