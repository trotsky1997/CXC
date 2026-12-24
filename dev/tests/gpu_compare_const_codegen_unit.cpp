#include "../src/gpu_compile/compare_const_codegen.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <vector>

using namespace cxc::gpu_compile;

namespace {

void require(bool condition, const char* message) {
  if (!condition) {
    std::fprintf(stderr, "FAIL: %s\n", message);
    std::exit(1);
  }
}

std::uint32_t read32(const std::uint8_t* p) {
  return static_cast<std::uint32_t>(p[0]) |
         (static_cast<std::uint32_t>(p[1]) << 8) |
         (static_cast<std::uint32_t>(p[2]) << 16) |
         (static_cast<std::uint32_t>(p[3]) << 24);
}

void expect_bytes(const CompareConstIR& ir, const std::uint8_t* bytes, std::size_t size) {
  const auto code = encode_compare_const_cpu(ir);
  require(code.status == CompareStatus::ok && code.size == size, "golden size/status");
  require(std::memcmp(code.bytes, bytes, size) == 0, "golden bytes");
}

// Compare bit patterns without signed overflow or implementation-defined casts.
bool expected(CompareOp op, unsigned width, std::uint64_t a, std::uint64_t b) {
  const std::uint64_t mask = width == 64 ? ~std::uint64_t{0} : 0xffffffffull;
  const std::uint64_t sign = std::uint64_t{1} << (width - 1);
  a &= mask;
  b &= mask;
  const bool signed_less = (a ^ sign) < (b ^ sign);
  switch (op) {
    case CompareOp::eq: return a == b;
    case CompareOp::ne: return a != b;
    case CompareOp::lt: return signed_less;
    case CompareOp::le: return signed_less || a == b;
    case CompareOp::gt: return !signed_less && a != b;
    case CompareOp::ge: return !signed_less;
    case CompareOp::ult: return a < b;
    case CompareOp::ule: return a <= b;
    case CompareOp::ugt: return a > b;
    case CompareOp::uge: return a >= b;
  }
  std::abort();
}

// Evaluate the emitted instruction sequence using its encoded immediates and
// condition codes. This also covers targets other than the host architecture.
bool evaluate_x86(const CompareConstIR& ir, const CompareConstCode& code,
                  std::uint64_t arg) {
  const bool wide = ir.width == 64;
  std::size_t pos = 0;
  if (wide) require(code.bytes[pos++] == 0x48, "x86 move REX");
  require(code.bytes[pos++] == 0x89, "x86 argument move");
  require(code.bytes[pos++] == (ir.abi == CompareAbi::sysv ? 0xF8 : 0xC8), "x86 ABI argument");
  if (wide) require(code.bytes[pos++] == 0x48, "x86 immediate REX");
  require(code.bytes[pos++] == 0xB9, "x86 immediate destination");
  std::uint64_t constant = 0;
  for (unsigned i = 0; i < (wide ? 8u : 4u); ++i)
    constant |= static_cast<std::uint64_t>(code.bytes[pos++]) << (8 * i);
  if (wide) require(code.bytes[pos++] == 0x48, "x86 compare REX");
  require(code.bytes[pos++] == 0x39 && code.bytes[pos++] == 0xC8, "x86 compare order");
  require(code.bytes[pos++] == 0x0F, "x86 setcc prefix");
  const auto cc = code.bytes[pos++];
  require(code.bytes[pos++] == 0xC0, "x86 setcc destination");
  require(code.bytes[pos++] == 0x0F && code.bytes[pos++] == 0xB6 &&
          code.bytes[pos++] == 0xC0 && code.bytes[pos++] == 0xC3 && pos == code.size,
          "x86 canonical return");
  if (!wide) arg = static_cast<std::uint32_t>(arg);
  const std::uint64_t sign = std::uint64_t{1} << (ir.width - 1);
  const bool z = arg == constant;
  const bool c = arg < constant;
  const bool sl = (arg ^ sign) < (constant ^ sign);
  switch (cc) {
    case 0x94: return z;
    case 0x95: return !z;
    case 0x9C: return sl;
    case 0x9E: return sl || z;
    case 0x9F: return !sl && !z;
    case 0x9D: return !sl;
    case 0x92: return c;
    case 0x96: return c || z;
    case 0x97: return !c && !z;
    case 0x93: return !c;
  }
  require(false, "unknown x86 condition");
  return false;
}

bool evaluate_arm(const CompareConstIR& ir, const CompareConstCode& code,
                  std::uint64_t arg) {
  const bool wide = ir.width == 64;
  require(code.size >= 16 && code.size % 4 == 0, "AArch64 size");
  std::size_t pos = 0;
  std::uint64_t constant = 0;
  bool first = true;
  while (pos + 12 < code.size) {
    const auto word = read32(code.bytes + pos);
    const auto base = word & 0xFF80001Fu;
    require(base == (first ? (wide ? 0xD2800009u : 0x52800009u)
                           : (wide ? 0xF2800009u : 0x72800009u)),
            "AArch64 constant materialization");
    const unsigned lane = (word >> 21) & 3u;
    require(wide || lane < 2, "AArch64 lane width");
    const auto part = static_cast<std::uint64_t>((word >> 5) & 0xffffu);
    const unsigned shift = lane * 16;
    constant = (constant & ~(std::uint64_t{0xffff} << shift)) | (part << shift);
    first = false;
    pos += 4;
  }
  require(!first, "AArch64 constant present");
  require(read32(code.bytes + pos) == (wide ? 0xEB09001Fu : 0x6B09001Fu),
          "AArch64 compare order");
  const auto cset = read32(code.bytes + pos + 4);
  require((cset & ~0xF000u) == 0x1A9F07E0u, "AArch64 canonical CSET");
  require(read32(code.bytes + pos + 8) == 0xD65F03C0u, "AArch64 return");
  if (!wide) arg = static_cast<std::uint32_t>(arg);
  const std::uint64_t sign = std::uint64_t{1} << (ir.width - 1);
  const bool z = arg == constant;
  const bool carry = arg >= constant;
  const bool sl = (arg ^ sign) < (constant ^ sign);
  // CSET's encoded condition is inverted from the requested condition.
  switch (((cset >> 12) & 15u) ^ 1u) {
    case 0: return z;
    case 1: return !z;
    case 11: return sl;
    case 13: return sl || z;
    case 12: return !sl && !z;
    case 10: return !sl;
    case 3: return !carry;
    case 9: return !carry || z;
    case 8: return carry && !z;
    case 2: return carry;
  }
  require(false, "unknown AArch64 condition");
  return false;
}

void test_golden() {
  const std::uint8_t sysv[] = {
      0x48, 0x89, 0xF8, 0x48, 0xB9, 0xEF, 0xCD, 0xAB, 0x89, 0x67, 0x45, 0x23, 0x01,
      0x48, 0x39, 0xC8, 0x0F, 0x9C, 0xC0, 0x0F, 0xB6, 0xC0, 0xC3};
  expect_bytes({CompareTarget::x86_64, CompareAbi::sysv, CompareOp::lt, 64,
                0x0123456789abcdefull}, sysv, sizeof(sysv));
  const std::uint8_t win[] = {
      0x89, 0xC8, 0xB9, 0xFF, 0xFF, 0xFF, 0xFF,
      0x39, 0xC8, 0x0F, 0x96, 0xC0, 0x0F, 0xB6, 0xC0, 0xC3};
  expect_bytes({CompareTarget::x86_64, CompareAbi::win64, CompareOp::ule, 32,
                0xffffffffffffffffull}, win, sizeof(win));
  const std::uint8_t arm[] = {
      0x09, 0x00, 0x80, 0x52, 0x1F, 0x00, 0x09, 0x6B,
      0xE0, 0x17, 0x9F, 0x1A, 0xC0, 0x03, 0x5F, 0xD6};
  expect_bytes({CompareTarget::aarch64, CompareAbi::aapcs64, CompareOp::eq, 32, 0},
               arm, sizeof(arm));
}

void test_errors() {
  const CompareConstIR cases[] = {
      {CompareTarget::x86_64, CompareAbi::aapcs64, CompareOp::eq, 32, 0},
      {CompareTarget::aarch64, CompareAbi::sysv, CompareOp::eq, 32, 0},
      {static_cast<CompareTarget>(255), CompareAbi::sysv, CompareOp::eq, 32, 0},
      {CompareTarget::x86_64, static_cast<CompareAbi>(255), CompareOp::eq, 32, 0},
      {CompareTarget::x86_64, CompareAbi::sysv, CompareOp::eq, 16, 0},
      {CompareTarget::aarch64, CompareAbi::aapcs64, static_cast<CompareOp>(255), 64, 0},
      {CompareTarget::x86_64, CompareAbi::win64, CompareOp::ne, 0, 0}};
  for (std::size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
    const auto code = encode_compare_const_cpu(cases[i]);
    require(code.status == (i < 4 ? CompareStatus::unsupported_target_abi
                                  : CompareStatus::unsupported_operation), "error status");
    require(code.size == 0, "error size");
    for (auto byte : code.bytes) require(byte == 0, "error bytes");
  }
}

} // namespace

int main() {
  test_golden();
  test_errors();
  const std::uint64_t values[] = {
      0, 1, 2, 0x7fffffffull, 0x80000000ull, 0xffffffffull,
      0x100000000ull, 0x7fffffffffffffffull, 0x8000000000000000ull,
      0xffffffffffffffffull, 0x0123456789abcdefull, 0x0001000000000000ull,
      0x00000000ffff0000ull, 0xffff000000000000ull};
  const CompareOp ops[] = {CompareOp::eq, CompareOp::ne, CompareOp::lt, CompareOp::le,
      CompareOp::gt, CompareOp::ge, CompareOp::ult, CompareOp::ule, CompareOp::ugt,
      CompareOp::uge};
  std::vector<CompareConstIR> records;
  for (unsigned target = 0; target < 3; ++target) {
    const auto arch = target == 2 ? CompareTarget::aarch64 : CompareTarget::x86_64;
    const auto abi = target == 0 ? CompareAbi::sysv : target == 1 ? CompareAbi::win64
                                                                  : CompareAbi::aapcs64;
    for (unsigned width : {32u, 64u}) {
      for (auto op : ops) {
        for (auto constant : values) {
          CompareConstIR ir{arch, abi, op, static_cast<std::uint8_t>(width), constant};
          records.push_back(ir);
          const auto code = encode_compare_const_cpu(ir);
          require(code.status == CompareStatus::ok && code.size > 0 &&
                  code.size <= sizeof(code.bytes), "valid code");
          for (auto arg : values) {
            const bool actual = target == 2 ? evaluate_arm(ir, code, arg)
                                            : evaluate_x86(ir, code, arg);
            require(actual == expected(op, width, arg, constant), "comparison semantics");
          }
        }
      }
    }
  }
  // Include invalid records in the CUDA parity batch as well.
  records.push_back({CompareTarget::x86_64, CompareAbi::aapcs64, CompareOp::eq, 32, 0});
  records.push_back({CompareTarget::aarch64, CompareAbi::aapcs64,
                     static_cast<CompareOp>(255), 64, 0});
  records.push_back({CompareTarget::x86_64, CompareAbi::sysv, CompareOp::eq, 16, 0});

#if defined(CXC_COMPARE_CONST_TEST_CUDA)
  require(encode_compare_const_batch_cuda(nullptr, nullptr, 0) == CompareStatus::ok,
          "empty CUDA batch");
  CompareConstCode dummy{};
  const CompareConstIR input{};
  require(encode_compare_const_batch_cuda(nullptr, &dummy, 1) == CompareStatus::invalid_argument,
          "null CUDA input");
  require(encode_compare_const_batch_cuda(&input, nullptr, 1) == CompareStatus::invalid_argument,
          "null CUDA output");
  require(encode_compare_const_batch_cuda(&input, &dummy,
              (std::numeric_limits<std::size_t>::max)()) == CompareStatus::invalid_argument,
          "CUDA size overflow");
  std::vector<CompareConstCode> results(records.size());
  require(encode_compare_const_batch_cuda(records.data(), results.data(), records.size()) ==
          CompareStatus::ok, "CUDA transport");
  for (std::size_t i = 0; i < records.size(); ++i) {
    const auto cpu = encode_compare_const_cpu(records[i]);
    require(results[i].status == cpu.status && results[i].size == cpu.size &&
            std::memcmp(results[i].bytes, cpu.bytes, sizeof(cpu.bytes)) == 0,
            "CPU/CUDA parity");
  }
#endif

  std::puts("compare_const_codegen unit tests passed");
  return 0;
}
