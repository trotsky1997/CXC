#include "../src/gpu_compile/integer_bitcount_codegen.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <limits>

namespace {

using namespace cxc::gpu_compile;
using Op = IntegerBitcountOp;
using Target = UnaryTarget;
using Abi = UnaryAbi;
using Status = UnaryStatus;

int failures = 0;

void check(bool condition, const char* name) {
  if (!condition) {
    std::fprintf(stderr, "FAIL: %s\n", name);
    ++failures;
  }
}

void expect_bytes(const IntegerBitcountIR& ir, std::initializer_list<std::uint8_t> bytes,
                  const char* name) {
  const auto code = encode_integer_bitcount_cpu(ir);
  check(code.status == Status::ok && code.size == bytes.size() &&
        std::memcmp(code.bytes, bytes.begin(), bytes.size()) == 0, name);
}

void expect_error(const IntegerBitcountIR& ir, Status status, const char* name) {
  const auto code = encode_integer_bitcount_cpu(ir);
  check(code.status == status && code.size == 0, name);
}

void test_x86() {
  expect_bytes({Target::x86_64, Abi::sysv, Op::clz, 32},
               {0x89,0xF8,0x0F,0xBD,0xC0,0x74,0x04,0x83,0xF0,0x1F,0xC3,0xB8,0x20,0,0,0,0xC3},
               "sysv clz32");
  expect_bytes({Target::x86_64, Abi::win64, Op::ctz, 32},
               {0x89,0xC8,0x0F,0xBC,0xC0,0x74,0x01,0xC3,0xB8,0x20,0,0,0,0xC3},
               "win64 ctz32");
  expect_bytes({Target::x86_64, Abi::win64, Op::clz, 64},
               {0x48,0x89,0xC8,0x48,0x0F,0xBD,0xC0,0x74,0x04,0x83,0xF0,0x3F,0xC3,0xB8,0x40,0,0,0,0xC3},
               "win64 clz64");
  expect_bytes({Target::x86_64, Abi::sysv, Op::ctz, 64},
               {0x48,0x89,0xF8,0x48,0x0F,0xBC,0xC0,0x74,0x01,0xC3,0xB8,0x40,0,0,0,0xC3},
               "sysv ctz64");
  for (const auto abi : {Abi::sysv, Abi::win64}) {
    for (const std::uint8_t width : {32, 64}) {
      for (const auto op : {Op::clz, Op::ctz}) {
        const auto code = encode_integer_bitcount_cpu({Target::x86_64, abi, op, width});
        const std::size_t prefix = width == 64 ? 3 : 2;
        const std::size_t branch = prefix + (width == 64 ? 4 : 3);
        const std::size_t zero = branch + 2 + (op == Op::clz ? 4 : 1);
        check(code.status == Status::ok && code.size == zero + 6 &&
              code.bytes[branch] == 0x74 && code.bytes[branch + 1] == zero - branch - 2 &&
              code.bytes[zero] == 0xB8 && code.bytes[zero + 1] == width &&
              code.bytes[zero + 5] == 0xC3, "x86 zero branch and result");
      }
    }
  }
}

void test_arm() {
  expect_bytes({Target::aarch64, Abi::aapcs64, Op::clz, 32},
               {0x00,0x10,0xC0,0x5A,0xC0,0x03,0x5F,0xD6}, "arm clz32");
  expect_bytes({Target::aarch64, Abi::aapcs64, Op::clz, 64},
               {0x00,0x10,0xC0,0xDA,0xC0,0x03,0x5F,0xD6}, "arm clz64");
  expect_bytes({Target::aarch64, Abi::aapcs64, Op::ctz, 32},
               {0x00,0x00,0xC0,0x5A,0x00,0x10,0xC0,0x5A,0xC0,0x03,0x5F,0xD6}, "arm ctz32");
  expect_bytes({Target::aarch64, Abi::aapcs64, Op::ctz, 64},
               {0x00,0x00,0xC0,0xDA,0x00,0x10,0xC0,0xDA,0xC0,0x03,0x5F,0xD6}, "arm ctz64");
}

void test_errors() {
  expect_error({Target::x86_64, Abi::aapcs64, Op::clz, 32},
               Status::unsupported_target_abi, "x86 abi");
  expect_error({Target::aarch64, Abi::sysv, Op::ctz, 64},
               Status::unsupported_target_abi, "arm abi");
  expect_error({static_cast<Target>(255), Abi::sysv, Op::clz, 32},
               Status::unsupported_target_abi, "unknown target");
  expect_error({Target::x86_64, static_cast<Abi>(255), Op::clz, 32},
               Status::unsupported_target_abi, "unknown abi");
  for (const std::uint8_t width : {0, 8, 16, 33, 63, 65, 255})
    expect_error({Target::x86_64, Abi::sysv, Op::clz, width},
                 Status::unsupported_operation, "invalid width");
  expect_error({Target::aarch64, Abi::aapcs64, static_cast<Op>(255), 64},
               Status::unsupported_operation, "invalid operation");
}

void test_cuda() {
#if defined(CXC_TEST_BITCOUNT_CUDA)
  IntegerBitcountIR records[257]{};
  IntegerBitcountCode results[257]{};
  for (std::size_t i = 0; i < 257; ++i) {
    const auto target = i % 3 == 2 ? Target::aarch64 : Target::x86_64;
    const auto abi = i % 3 == 2 ? Abi::aapcs64 : i % 3 == 1 ? Abi::win64 : Abi::sysv;
    records[i] = {target, abi, i % 2 ? Op::ctz : Op::clz,
                  static_cast<std::uint8_t>((i / 2) % 2 ? 64 : 32)};
    if (i % 17 == 0) records[i].width = 16;
    if (i % 19 == 0) records[i].abi = static_cast<Abi>(255);
    if (i % 23 == 0) records[i].op = static_cast<Op>(255);
  }
  check(encode_integer_bitcount_batch_cuda(nullptr, nullptr, 0) == Status::ok, "empty batch");
  check(encode_integer_bitcount_batch_cuda(nullptr, results, 1) == Status::invalid_argument, "null records");
  check(encode_integer_bitcount_batch_cuda(records, nullptr, 1) == Status::invalid_argument, "null results");
  check(encode_integer_bitcount_batch_cuda(records, results, std::numeric_limits<std::size_t>::max()) ==
        Status::invalid_argument, "batch overflow");
  const auto status = encode_integer_bitcount_batch_cuda(records, results, 257);
  check(status == Status::ok, "CUDA batch");
  if (status != Status::ok) return;
  for (std::size_t i = 0; i < 257; ++i) {
    const auto expected = encode_integer_bitcount_cpu(records[i]);
    check(results[i].status == expected.status && results[i].size == expected.size &&
          std::memcmp(results[i].bytes, expected.bytes, sizeof(expected.bytes)) == 0,
          "CPU CUDA agreement");
  }
#endif
}

} // namespace

int main() {
  test_x86();
  test_arm();
  test_errors();
  test_cuda();
  return failures == 0 ? 0 : 1;
}
