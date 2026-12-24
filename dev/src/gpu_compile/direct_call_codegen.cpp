#include "direct_call_codegen.hpp"

namespace cxc { namespace gpu_compile {

DirectCallCode encode_direct_call_cpu(::gpu_compile::Target target,
                                      ::gpu_compile::Abi abi,
                                      lowir::SymbolId local_symbol) {
    DirectCallCode result;
    if (local_symbol == lowir::kNoId) return result;
    if (target != ::gpu_compile::Target::X86_64 &&
        target != ::gpu_compile::Target::AArch64) {
        result.status = DirectCallStatus::unsupported_target;
        return result;
    }
    if ((target==::gpu_compile::Target::X86_64 && abi!=::gpu_compile::Abi::SysV && abi!=::gpu_compile::Abi::Win64) ||
        (target==::gpu_compile::Target::AArch64 && abi!=::gpu_compile::Abi::AAPCS64)) {
        result.status = DirectCallStatus::unsupported_abi;
        return result;
    }

    if (target == ::gpu_compile::Target::X86_64) {
        const std::uint8_t stack=abi==::gpu_compile::Abi::Win64?0x28:0x08;
        // SysV entry RSP is 8 modulo 16. Align it before CALL.
        // sub rsp, 8
        // call rel32
        // add rsp, 8
        // ret
        result.bytes = {
            0x48, 0x83, 0xec, stack,
            0xe8, 0x00, 0x00, 0x00, 0x00,
            0x48, 0x83, 0xc4, stack,
            0xc3
        };
        // The numeric relocation uses the field address as P, whereas CALL
        // interprets its displacement relative to the following instruction.
        result.relocations.push_back({local_symbol, 5,
            DirectCallRelocationKind::x86_signed_pc_relative32, -4});
    } else {
        // stp x29, x30, [sp, #-16]!
        // bl imm26
        // ldp x29, x30, [sp], #16
        // ret
        // Save the incoming link register across BL and preserve SP alignment.
        result.bytes = {
            0xfd, 0x7b, 0xbf, 0xa9,
            0x00, 0x00, 0x00, 0x94,
            0xfd, 0x7b, 0xc1, 0xa8,
            0xc0, 0x03, 0x5f, 0xd6
        };
        result.relocations.push_back({local_symbol, 4,
            DirectCallRelocationKind::aarch64_call26, 0});
    }
    result.status = DirectCallStatus::ok;
    return result;
}

bool direct_call_numeric_relocation(const DirectCallRelocation& relocation,
                                    std::uint64_t symbol_value,
                                    RelocationInput& output) {
    if (relocation.symbol == lowir::kNoId ||
        relocation.kind != DirectCallRelocationKind::x86_signed_pc_relative32)
        return false;
    RelocationInput input;
    input.symbol_value = symbol_value;
    input.place_offset = relocation.offset;
    input.addend = relocation.addend;
    input.kind = RelocationKind::signed_pc_relative32;
    output = input;
    return true;
}

} } // namespace cxc::gpu_compile
