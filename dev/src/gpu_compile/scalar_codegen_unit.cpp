#include "scalar_codegen.hpp"

#include <cassert>
#include <cstdint>

using cxc::gpu_compile::ScalarTarget;
using cxc::gpu_compile::encode_return_u32;

int main() {
  {
    const auto code = encode_return_u32(ScalarTarget::x86_64, 0x12345678u);
    const std::uint8_t expected[] = {0xB8, 0x78, 0x56, 0x34, 0x12, 0xC3};
    assert(code.size == sizeof(expected));
    for (unsigned i = 0; i < sizeof(expected); ++i) assert(code.bytes[i] == expected[i]);
  }
  {
    const auto code = encode_return_u32(ScalarTarget::x86_64, 0u);
    const std::uint8_t expected[] = {0xB8, 0x00, 0x00, 0x00, 0x00, 0xC3};
    assert(code.size == sizeof(expected));
    for (unsigned i = 0; i < sizeof(expected); ++i) assert(code.bytes[i] == expected[i]);
  }
  {
    const auto code = encode_return_u32(ScalarTarget::aarch64, 0x12345678u);
    const std::uint8_t expected[] = {
        0x00, 0xCF, 0x8A, 0x52, // movz w0, #0x5678
        0x80, 0x46, 0xA2, 0x72, // movk w0, #0x1234, lsl #16
        0xC0, 0x03, 0x5F, 0xD6  // ret
    };
    assert(code.size == sizeof(expected));
    for (unsigned i = 0; i < sizeof(expected); ++i) assert(code.bytes[i] == expected[i]);
  }
  {
    const auto code = encode_return_u32(ScalarTarget::aarch64, 7u);
    const std::uint8_t expected[] = {0xE0, 0x00, 0x80, 0x52, 0xC0, 0x03, 0x5F, 0xD6};
    assert(code.size == sizeof(expected));
    for (unsigned i = 0; i < sizeof(expected); ++i) assert(code.bytes[i] == expected[i]);
  }
  return 0;
}
