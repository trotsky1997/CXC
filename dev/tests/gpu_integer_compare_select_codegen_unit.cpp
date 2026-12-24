#include "gpu_compile/integer_compare_select_codegen.hpp"
#include <cassert>
#include <initializer_list>

using namespace cxc::gpu_compile;

static void expect_bytes(const CompareCode& code, std::initializer_list<std::uint8_t> expected) {
    assert(code.status == CompareStatus::ok);
    assert(code.size == expected.size());
    unsigned i = 0;
    for (auto byte : expected) assert(code.bytes[i++] == byte);
}

int main() {
    // Existing aggregate initializers retain arity three.
    auto a = encode_integer_compare_select({CompareTarget::x86_64, CompareAbi::sysv, CompareOp::lt, 64});
    assert(a.status == CompareStatus::ok && a.size == 11 && a.bytes[a.size - 1] == 0xc3);
    auto b = encode_integer_compare_select({CompareTarget::aarch64, CompareAbi::aapcs64, CompareOp::uge, 32});
    assert(b.status == CompareStatus::ok && b.size == 12);

    // Four independent arguments, including both high Win64 argument registers.
    expect_bytes(encode_integer_compare_select({CompareTarget::x86_64, CompareAbi::sysv, CompareOp::lt, 32, 4}),
                 {0x89,0xc8,0x39,0xf7,0x0f,0x4c,0xc2,0xc3});
    expect_bytes(encode_integer_compare_select({CompareTarget::x86_64, CompareAbi::sysv, CompareOp::lt, 64, 4}),
                 {0x48,0x89,0xc8,0x48,0x39,0xf7,0x48,0x0f,0x4c,0xc2,0xc3});
    expect_bytes(encode_integer_compare_select({CompareTarget::x86_64, CompareAbi::win64, CompareOp::uge, 32, 4}),
                 {0x44,0x89,0xc8,0x39,0xd1,0x41,0x0f,0x43,0xc0,0xc3});
    expect_bytes(encode_integer_compare_select({CompareTarget::x86_64, CompareAbi::win64, CompareOp::uge, 64, 4}),
                 {0x4c,0x89,0xc8,0x48,0x39,0xd1,0x49,0x0f,0x43,0xc0,0xc3});

    // Check every predicate for both widths and both x86-64 ABIs.
    const std::uint8_t conditions[] = {0x44,0x45,0x4c,0x4e,0x4f,0x4d,0x42,0x46,0x47,0x43};
    for (auto abi : {CompareAbi::sysv, CompareAbi::win64}) {
        for (std::uint8_t width : {32, 64}) {
            for (unsigned op = 0; op < 10; ++op) {
                auto code = encode_integer_compare_select({CompareTarget::x86_64, abi, static_cast<CompareOp>(op), width, 4});
                assert(code.status == CompareStatus::ok);
                const unsigned cc_index = code.size - 3;
                assert(code.bytes[cc_index - 1] == 0x0f);
                assert(code.bytes[cc_index] == conditions[op]);
                assert(code.bytes[cc_index + 1] == (abi == CompareAbi::win64 ? 0xc0 : 0xc2));
                assert(code.bytes[cc_index + 2] == 0xc3);
            }
        }
    }

    // Preserve the original three-argument instruction sequences.
    expect_bytes(encode_integer_compare_select({CompareTarget::x86_64, CompareAbi::sysv, CompareOp::eq, 32, 3}),
                 {0x89,0xd0,0x39,0xf7,0x0f,0x44,0xc7,0xc3});
    expect_bytes(encode_integer_compare_select({CompareTarget::x86_64, CompareAbi::win64, CompareOp::eq, 64, 3}),
                 {0x4c,0x89,0xc0,0x48,0x39,0xd1,0x48,0x0f,0x44,0xc1,0xc3});

    for (auto target : {CompareTarget::x86_64, CompareTarget::aarch64}) {
        const auto abi = target == CompareTarget::x86_64 ? CompareAbi::sysv : CompareAbi::aapcs64;
        for (std::uint8_t arity : {0, 1, 2, 5, 255}) {
            auto code = encode_integer_compare_select({target, abi, CompareOp::eq, 32, arity});
            assert(code.status == CompareStatus::unsupported_operation && code.size == 0);
        }
    }
    for (std::uint8_t width : {32, 64}) {
        auto code = encode_integer_compare_select({CompareTarget::aarch64, CompareAbi::aapcs64, CompareOp::eq, width, 4});
        assert(code.status == CompareStatus::unsupported_operation && code.size == 0);
    }
    auto bad_width = encode_integer_compare_select({CompareTarget::x86_64, CompareAbi::sysv, CompareOp::eq, 16, 4});
    auto bad_op = encode_integer_compare_select({CompareTarget::x86_64, CompareAbi::sysv, static_cast<CompareOp>(255), 32, 4});
    assert(bad_width.status == CompareStatus::unsupported_operation && bad_width.size == 0);
    assert(bad_op.status == CompareStatus::unsupported_operation && bad_op.size == 0);
}
