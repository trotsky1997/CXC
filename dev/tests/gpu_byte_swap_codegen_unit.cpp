#include "../src/gpu_compile/byte_swap_codegen.hpp"

#include <cassert>
#include <cstdint>

using cxc::gpu_compile::ByteSwapCode;
using cxc::gpu_compile::ByteSwapIR;
using cxc::gpu_compile::ByteSwapOp;
using cxc::gpu_compile::UnaryAbi;
using cxc::gpu_compile::UnaryStatus;
using cxc::gpu_compile::UnaryTarget;
using cxc::gpu_compile::encode_byte_swap_cpu;

namespace {

void expect(const ByteSwapCode& code, const std::uint8_t* bytes, std::uint8_t size) {
  assert(code.status == UnaryStatus::ok);
  assert(code.size == size);
  for (std::uint8_t i = 0; i < size; ++i) assert(code.bytes[i] == bytes[i]);
}

} // namespace

int main() {
  const ByteSwapIR x86_sysv32{UnaryTarget::x86_64, UnaryAbi::sysv, ByteSwapOp::bswap, 32};
  const std::uint8_t sysv32[] = {0x89, 0xF8, 0x0F, 0xC8, 0xC3};
  expect(encode_byte_swap_cpu(x86_sysv32), sysv32, sizeof(sysv32));

  const ByteSwapIR x86_win64_32{UnaryTarget::x86_64, UnaryAbi::win64, ByteSwapOp::bswap, 32};
  const std::uint8_t win32[] = {0x89, 0xC8, 0x0F, 0xC8, 0xC3};
  expect(encode_byte_swap_cpu(x86_win64_32), win32, sizeof(win32));

  const ByteSwapIR x86_sysv64{UnaryTarget::x86_64, UnaryAbi::sysv, ByteSwapOp::bswap, 64};
  const std::uint8_t sysv64[] = {0x48, 0x89, 0xF8, 0x48, 0x0F, 0xC8, 0xC3};
  expect(encode_byte_swap_cpu(x86_sysv64), sysv64, sizeof(sysv64));

  const ByteSwapIR x86_win64_64{UnaryTarget::x86_64, UnaryAbi::win64, ByteSwapOp::bswap, 64};
  const std::uint8_t win64[] = {0x48, 0x89, 0xC8, 0x48, 0x0F, 0xC8, 0xC3};
  expect(encode_byte_swap_cpu(x86_win64_64), win64, sizeof(win64));

  const ByteSwapIR arm32{UnaryTarget::aarch64, UnaryAbi::aapcs64, ByteSwapOp::bswap, 32};
  const std::uint8_t rev32[] = {0x00, 0x08, 0xC0, 0x5A, 0xC0, 0x03, 0x5F, 0xD6};
  expect(encode_byte_swap_cpu(arm32), rev32, sizeof(rev32));

  const ByteSwapIR arm64{UnaryTarget::aarch64, UnaryAbi::aapcs64, ByteSwapOp::bswap, 64};
  const std::uint8_t rev64[] = {0x00, 0x0C, 0xC0, 0xDA, 0xC0, 0x03, 0x5F, 0xD6};
  expect(encode_byte_swap_cpu(arm64), rev64, sizeof(rev64));

  const ByteSwapIR unsupported{UnaryTarget::x86_64, UnaryAbi::aapcs64, ByteSwapOp::bswap, 32};
  const ByteSwapCode bad_abi = encode_byte_swap_cpu(unsupported);
  assert(bad_abi.status == UnaryStatus::unsupported_target_abi);
  assert(bad_abi.size == 0);

  const ByteSwapIR bad_width{UnaryTarget::x86_64, UnaryAbi::sysv, ByteSwapOp::bswap, 16};
  const ByteSwapCode bad_width_code = encode_byte_swap_cpu(bad_width);
  assert(bad_width_code.status == UnaryStatus::unsupported_operation);
  assert(bad_width_code.size == 0);
}
