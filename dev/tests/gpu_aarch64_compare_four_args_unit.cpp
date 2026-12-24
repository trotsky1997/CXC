#include "../src/gpu_compile/aarch64_compare_four_args.hpp"

#include <cassert>
#include <cstdint>
#include <vector>

namespace {
using namespace cxc::gpu_compile;

std::uint32_t instruction(const CompareCode& code, unsigned index) {
    const unsigned offset = index * 4;
    return static_cast<std::uint32_t>(code.bytes[offset]) |
           (static_cast<std::uint32_t>(code.bytes[offset + 1]) << 8) |
           (static_cast<std::uint32_t>(code.bytes[offset + 2]) << 16) |
           (static_cast<std::uint32_t>(code.bytes[offset + 3]) << 24);
}

void check_equal(const CompareCode& a, const CompareCode& b) {
    assert(a.status == b.status);
    assert(a.size == b.size);
    for (unsigned i = 0; i < a.size; ++i) assert(a.bytes[i] == b.bytes[i]);
}

void check_encodings() {
    const CompareOp predicates[] = {
        CompareOp::eq, CompareOp::ne, CompareOp::lt, CompareOp::le, CompareOp::gt,
        CompareOp::ge, CompareOp::ult, CompareOp::ule, CompareOp::ugt, CompareOp::uge
    };
    const std::uint32_t conditions[] = {0, 1, 11, 13, 12, 10, 3, 9, 8, 2};
    for (unsigned width : {32u, 64u}) {
        for (unsigned p = 0; p < sizeof(predicates) / sizeof(predicates[0]); ++p) {
            Aarch64CompareFourArgsIR ir;
            ir.width = static_cast<std::uint8_t>(width);
            ir.predicate = predicates[p];
            const CompareCode code = encode_aarch64_compare_four_args_cpu(ir);
            assert(code.status == CompareStatus::ok);
            assert(code.size == 12);
            assert(instruction(code, 0) == (width == 64 ? 0xeb01001fu : 0x6b01001fu));
            assert(instruction(code, 1) == ((width == 64 ? 0x9a830040u : 0x1a830040u) |
                                             (conditions[p] << 12)));
            assert(instruction(code, 2) == 0xd65f03c0u);
            check_equal(code, encode_aarch64_compare_four_args(ir));
        }
    }
}

void check_rejections() {
    Aarch64CompareFourArgsIR ir;
    ir.target = CompareTarget::x86_64;
    ir.width = 8;
    CompareCode code = encode_aarch64_compare_four_args_cpu(ir);
    assert(code.status == CompareStatus::unsupported_target_abi && code.size == 0);
    ir = {};
    ir.abi = CompareAbi::sysv;
    code = encode_aarch64_compare_four_args_cpu(ir);
    assert(code.status == CompareStatus::unsupported_target_abi && code.size == 0);
    for (unsigned i = 0; i < 4; ++i) {
        ir = {};
        if (i == 0) ir.width = 16;
        if (i == 1) ir.arity = 3;
        if (i == 2) ir.type = Aarch64CompareType::floating;
        if (i == 3) ir.predicate = static_cast<CompareOp>(255);
        code = encode_aarch64_compare_four_args_cpu(ir);
        assert(code.status == CompareStatus::unsupported_operation && code.size == 0);
    }
}

void check_cpu_batch() {
    const auto empty = encode_aarch64_compare_four_args_batch_cpu({});
    assert(empty && empty.used == Device::cpu && empty.value.empty());
    std::vector<Aarch64CompareFourArgsIR> records(3);
    records[0].predicate = CompareOp::lt;
    records[1].arity = 2;
    records[2].width = 64;
    records[2].predicate = CompareOp::uge;
    const auto result = encode_aarch64_compare_four_args_batch_cpu(records);
    assert(result && result.used == Device::cpu && result.value.size() == records.size());
    for (std::size_t i = 0; i < records.size(); ++i)
        check_equal(result.value[i], encode_aarch64_compare_four_args_cpu(records[i]));
}

} // namespace

int main() {
    check_encodings();
    check_rejections();
    check_cpu_batch();
}
