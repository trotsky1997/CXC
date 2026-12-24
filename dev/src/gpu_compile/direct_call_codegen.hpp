#pragma once

#include <cstdint>
#include <vector>
#include "lowir_leaf_codegen.hpp"
#include "relocation.hpp"

namespace cxc { namespace gpu_compile {

// A symbolic reference to an explicitly selected local function.
// The caller must establish that the symbol is local and has the same ABI
// as the wrapper. No symbol lookup or linking is performed here.
enum class DirectCallRelocationKind : std::uint8_t {
    x86_signed_pc_relative32,
    aarch64_call26
};

struct DirectCallRelocation {
    lowir::SymbolId symbol = lowir::kNoId;
    std::uint32_t offset = 0;
    DirectCallRelocationKind kind = DirectCallRelocationKind::x86_signed_pc_relative32;
    // x86 uses S + addend - P, with P at the rel32 field.
    // AArch64 uses (S + addend - P) / 4, with P at the BL instruction.
    std::int64_t addend = 0;
};

enum class DirectCallStatus : std::uint8_t {
    ok,
    invalid_symbol,
    unsupported_target,
    unsupported_abi
};

struct DirectCallCode {
    DirectCallStatus status = DirectCallStatus::invalid_symbol;
    std::vector<std::uint8_t> bytes;
    std::vector<DirectCallRelocation> relocations;
};

// Emit a scalar forwarding wrapper for a register-only call signature.
// Arguments and return registers are passed through unchanged. The caller
// must exclude stack-passed arguments, variadic signatures and other ABI
// requirements that need argument marshalling. Supports SysV/Win64 on x86-64 and AAPCS64 on AArch64. The result contains an unresolved relocation.
DirectCallCode encode_direct_call_cpu(::gpu_compile::Target target,
                                      ::gpu_compile::Abi abi,
                                      lowir::SymbolId local_symbol);

// Convert an x86 relocation to the existing numeric relocation model after
// symbol resolution. AArch64 call26 requires instruction-bit relocation and
// cannot be represented by RelocationInput.
bool direct_call_numeric_relocation(const DirectCallRelocation& relocation,
                                    std::uint64_t symbol_value,
                                    RelocationInput& output);

} } // namespace cxc::gpu_compile
