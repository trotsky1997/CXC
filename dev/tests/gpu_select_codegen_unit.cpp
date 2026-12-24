#include "../src/gpu_compile/select_codegen.hpp"

#include <cassert>
#include <cstdint>
#include <vector>

using namespace gpu_compile;

namespace {

void expect(const SelectIR& ir, const std::uint8_t* bytes, std::uint8_t size) {
  const SelectCode code = encode_select_cpu(ir);
  assert(code.status == Status::Ok);
  assert(code.size == size);
  for (std::uint8_t i = 0; i < size; ++i) assert(code.bytes[i] == bytes[i]);
}

} // namespace

int main() {
  const std::uint8_t sysv32[] = {0x89,0xF0,0x85,0xFF,0x0F,0x44,0xC2,0xC3};
  const std::uint8_t sysv64[] = {0x48,0x89,0xF0,0x85,0xFF,0x48,0x0F,0x44,0xC2,0xC3};
  const std::uint8_t win32[] = {0x89,0xD0,0x85,0xC9,0x41,0x0F,0x44,0xC0,0xC3};
  const std::uint8_t win64[] = {0x48,0x89,0xD0,0x85,0xC9,0x49,0x0F,0x44,0xC0,0xC3};
  const std::uint8_t arm32[] = {0x1F,0x00,0x00,0x71,0x20,0x10,0x82,0x1A,0xC0,0x03,0x5F,0xD6};
  const std::uint8_t arm64[] = {0x1F,0x00,0x00,0x71,0x20,0x10,0x82,0x9A,0xC0,0x03,0x5F,0xD6};
  expect({Target::X86_64, Abi::SysV, 32}, sysv32, sizeof(sysv32));
  expect({Target::X86_64, Abi::SysV, 64}, sysv64, sizeof(sysv64));
  expect({Target::X86_64, Abi::Win64, 32}, win32, sizeof(win32));
  expect({Target::X86_64, Abi::Win64, 64}, win64, sizeof(win64));
  expect({Target::AArch64, Abi::AAPCS64, 32}, arm32, sizeof(arm32));
  expect({Target::AArch64, Abi::AAPCS64, 64}, arm64, sizeof(arm64));

  const std::uint8_t arm64_condition64[] = {0x1F,0x00,0x00,0xF1,0x20,0x10,0x82,0x9A,0xC0,0x03,0x5F,0xD6};
  expect({Target::AArch64, Abi::AAPCS64, 64, 64}, arm64_condition64, sizeof(arm64_condition64));
#ifdef CXC_GPU_CUDA
  std::vector<SelectIR> records = {
      {Target::X86_64, Abi::SysV, 32},
      {Target::X86_64, Abi::Win64, 64},
      {Target::AArch64, Abi::AAPCS64, 32}};
  std::vector<SelectCode> results(records.size());
  assert(encode_select_batch_cuda(records.data(), results.data(), records.size()) == Status::Ok);
  for (std::size_t i = 0; i < records.size(); ++i) {
    const SelectCode expected = encode_select_cpu(records[i]);
    assert(results[i].status == expected.status);
    assert(results[i].size == expected.size);
    for (std::uint8_t j = 0; j < expected.size; ++j)
      assert(results[i].bytes[j] == expected.bytes[j]);
  }
#endif
  return 0;
}
