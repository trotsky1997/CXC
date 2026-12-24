#include "../src/gpu_compile/direct_call_codegen.hpp"

#include <cassert>
#include <cstdint>
#include <vector>

// Source-only unit test. No generated machine code is executed.
int main() {
    using namespace cxc::gpu_compile;
    using ::gpu_compile::Target;
    using ::gpu_compile::Abi;
    const lowir::SymbolId symbol = 7;

    const auto x86 = encode_direct_call_cpu(Target::X86_64, Abi::SysV, symbol);
    assert(x86.status == DirectCallStatus::ok);
    const std::vector<std::uint8_t> x86_expected = {
        0x48, 0x83, 0xec, 0x08,
        0xe8, 0x00, 0x00, 0x00, 0x00,
        0x48, 0x83, 0xc4, 0x08, 0xc3
    };
    assert(x86.bytes == x86_expected);
    assert(x86.relocations.size() == 1);
    const auto& xr = x86.relocations.front();
    assert(xr.symbol == symbol && xr.offset == 5 && xr.addend == -4);
    assert(xr.kind == DirectCallRelocationKind::x86_signed_pc_relative32);

    RelocationInput numeric;
    const bool lowered = direct_call_numeric_relocation(xr, 0x1200, numeric);
    assert(lowered);
    assert(numeric.symbol_value == 0x1200 && numeric.place_offset == 5);
    assert(numeric.addend == -4 && numeric.kind == RelocationKind::signed_pc_relative32);

    const auto arm = encode_direct_call_cpu(Target::AArch64, Abi::AAPCS64, symbol);
    assert(arm.status == DirectCallStatus::ok);
    const std::vector<std::uint8_t> arm_expected = {
        0xfd, 0x7b, 0xbf, 0xa9,
        0x00, 0x00, 0x00, 0x94,
        0xfd, 0x7b, 0xc1, 0xa8,
        0xc0, 0x03, 0x5f, 0xd6
    };
    assert(arm.bytes == arm_expected);
    assert(arm.relocations.size() == 1);
    const auto& ar = arm.relocations.front();
    assert(ar.symbol == symbol && ar.offset == 4 && ar.addend == 0);
    assert(ar.kind == DirectCallRelocationKind::aarch64_call26);
    const bool arm_lowered = direct_call_numeric_relocation(ar, 0x1200, numeric);
    assert(!arm_lowered);
    assert(numeric.symbol_value == 0x1200 && numeric.place_offset == 5);

    const auto missing = encode_direct_call_cpu(Target::X86_64, Abi::SysV, lowir::kNoId);
    assert(missing.status == DirectCallStatus::invalid_symbol);
    assert(missing.bytes.empty() && missing.relocations.empty());

    const auto invalid_target = encode_direct_call_cpu(static_cast<Target>(255), Abi::SysV, symbol);
    assert(invalid_target.status == DirectCallStatus::unsupported_target);
    assert(invalid_target.bytes.empty() && invalid_target.relocations.empty());

    const auto invalid_abi = encode_direct_call_cpu(Target::X86_64, static_cast<Abi>(255), symbol);
    assert(invalid_abi.status == DirectCallStatus::unsupported_abi);
    assert(invalid_abi.bytes.empty() && invalid_abi.relocations.empty());

    DirectCallRelocation missing_relocation = xr;
    missing_relocation.symbol = lowir::kNoId;
    const bool missing_lowered = direct_call_numeric_relocation(missing_relocation, 0, numeric);
    assert(!missing_lowered);
    return 0;
}
