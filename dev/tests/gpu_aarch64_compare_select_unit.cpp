#include "../src/gpu_compile/aarch64_compare_select.hpp"

#include <cassert>
#include <cstdint>
#include <vector>

namespace {
using namespace cxc::gpu_compile;

std::uint32_t word(const CompareCode& code, unsigned offset) {
    return static_cast<std::uint32_t>(code.bytes[offset]) |
           (static_cast<std::uint32_t>(code.bytes[offset + 1]) << 8) |
           (static_cast<std::uint32_t>(code.bytes[offset + 2]) << 16) |
           (static_cast<std::uint32_t>(code.bytes[offset + 3]) << 24);
}

// Evaluate the A64 subtraction flags at the requested width.
bool condition(unsigned cc, std::uint64_t a, std::uint64_t b, unsigned width) {
    const std::uint64_t mask = width == 64 ? ~std::uint64_t(0) : 0xffffffffu;
    const std::uint64_t sign = std::uint64_t(1) << (width - 1);
    a &= mask;
    b &= mask;
    const std::uint64_t r = (a - b) & mask;
    const bool n = (r & sign) != 0, z = r == 0, c = a >= b;
    const bool v = ((a ^ b) & (a ^ r) & sign) != 0;
    switch (cc) {
    case 0: return z;
    case 1: return !z;
    case 11: return n != v;
    case 13: return n == v;
    case 12: return !z && n == v;
    case 10: return n == v;
    case 3: return !c;
    case 9: return !c || z;
    case 8: return c && !z;
    case 2: return c;
    default: assert(false); return false;
    }
}

bool expected(unsigned op, std::uint64_t a, std::uint64_t b, unsigned width) {
    const std::uint64_t mask = width == 64 ? ~std::uint64_t(0) : 0xffffffffu;
    const std::uint64_t sign = std::uint64_t(1) << (width - 1);
    a &= mask;
    b &= mask;
    const bool slt = (a ^ sign) < (b ^ sign);
    switch (op) {
    case 0: return a == b;
    case 1: return a != b;
    case 2: return slt;
    case 3: return !slt;
    case 4: return !slt && a != b;
    case 5: return slt || a == b;
    case 6: return a < b;
    case 7: return a <= b;
    case 8: return a > b;
    case 9: return a >= b;
    default: assert(false); return false;
    }
}

void test_encodings() {
    const unsigned conditions[] = {0, 1, 11, 13, 12, 10, 3, 9, 8, 2};
    const std::uint64_t values[] = {0, 1, 0x7fffffffu, 0x80000000u, 0xffffffffu,
        0x7fffffffffffffffULL, 0x8000000000000000ULL, ~std::uint64_t(0)};
    for (unsigned width : {32u, 64u}) {
        for (unsigned op = 0; op < 10; ++op) {
            Aarch64CompareSelectIR ir;
            ir.width = static_cast<std::uint8_t>(width);
            ir.predicate = static_cast<CompareOp>(op);
            for (bool boolean : {false, true}) {
                ir.result = boolean ? Aarch64CompareResult::boolean : Aarch64CompareResult::select;
                ir.arity = boolean ? 2 : 3;
                const CompareCode code = encode_aarch64_compare_select_cpu(ir);
                assert(code.status == CompareStatus::ok && code.size == 12);
                assert(word(code, 0) == (width == 64 ? 0xeb01001fu : 0x6b01001fu));
                const unsigned cc = conditions[op];
                const std::uint32_t select = boolean
                    ? (0x1a9f07e0u | ((cc ^ 1u) << 12))
                    : ((width == 64 ? 0x9a820000u : 0x1a820000u) | (cc << 12));
                assert(word(code, 4) == select);
                assert(word(code, 8) == 0xd65f03c0u);
                const unsigned encoded_cc = ((word(code, 4) >> 12) & 15u) ^ (boolean ? 1u : 0u);
                for (auto a : values)
                    for (auto b : values)
                        assert(condition(encoded_cc, a, b, width) == expected(op, a, b, width));
            }
        }
    }
}

void test_invalid_and_batch() {
    Aarch64CompareSelectIR valid;
    std::vector<Aarch64CompareSelectIR> records(1, valid);
    auto invalid = valid;
    invalid.width = 16;
    records.push_back(invalid);
    invalid = valid;
    invalid.arity = 2;
    records.push_back(invalid);
    invalid = valid;
    invalid.type = Aarch64CompareType::floating;
    records.push_back(invalid);
    invalid = valid;
    invalid.predicate = static_cast<CompareOp>(255);
    records.push_back(invalid);
    invalid = valid;
    invalid.result = Aarch64CompareResult::boolean;
    records.push_back(invalid);
    invalid = valid;
    invalid.result = static_cast<Aarch64CompareResult>(255);
    records.push_back(invalid);
    invalid = valid;
    invalid.target = CompareTarget::x86_64;
    records.push_back(invalid);
    invalid = valid;
    invalid.abi = CompareAbi::sysv;
    records.push_back(invalid);
    const auto batch = encode_aarch64_compare_select_batch_cpu(records);
    assert(batch && batch.used == Device::cpu && batch.value.size() == records.size());
    assert(batch.value[0].status == CompareStatus::ok && batch.value[0].size == 12);
    for (std::size_t i = 1; i < records.size(); ++i) {
        const auto& code = batch.value[i];
        assert(code.size == 0);
        assert(code.status == (i >= 7 ? CompareStatus::unsupported_target_abi : CompareStatus::unsupported_operation));
    }
    const auto empty = encode_aarch64_compare_select_batch_cpu({});
    assert(empty && empty.value.empty());
}
} // namespace

int main() {
    test_encodings();
    test_invalid_and_batch();
}
