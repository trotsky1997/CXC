// SPDX-License-Identifier: Apache-2.0
#include "elf_lowir_leaf.hpp"
#include "elf_direct_forward_call.hpp"
#include "lowir_leaf_codegen.hpp"
#include "native/object/elf_object.h"

#include <algorithm>
#include <string>

namespace cxc::gpu_compile {
namespace {
using Bytes = std::vector<std::uint8_t>;

bool valid_symbol(const std::string& symbol) {
    const auto letter = [](unsigned char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
    };
    return !symbol.empty() && symbol.size() <= 1024 && letter(symbol.front()) &&
        std::all_of(symbol.begin() + 1, symbol.end(), [&](unsigned char c) {
            return letter(c) || (c >= '0' && c <= '9');
        });
}

Outcome<Bytes> package_elf(const std::string& symbol, bool arm,
                           const std::uint8_t* bytes, std::size_t size, Device used) {
    Outcome<Bytes> result;
    result.used = used;
    native::object::ObjectFile object;
    if (arm) object.architecture = target_model::Architecture::AArch64;
    const auto section = object.add_section(".text", native::object::SectionKind::Text, 16);
    auto& text = object.sections[section];
    text.bytes.assign(bytes, bytes + size);
    text.size = text.bytes.size();
    native::object::Symbol function{};
    function.name = object.add_string(symbol);
    function.section = section;
    function.size = text.size;
    function.binding = native::object::Binding::Global;
    function.type = native::object::SymbolType::Function;
    object.add_symbol(function);
    native::object::encode_elf_object(object, result.value);
    if (result.value.empty()) result.error = "ELF object output failed";
    return result;
}

// A CUDA batch can succeed while its individual record is unsupported.
template<class Ir, class CpuEncoder>
Outcome<Bytes> encode_compare(const std::string& symbol, bool arm, const Ir& ir,
                              Device requested, CpuEncoder cpu
#if defined(CXC_GPU_CUDA)
                              , Outcome<std::vector<CompareCode>> (*cuda)(const std::vector<Ir>&)
#endif
                              ) {
    Outcome<Bytes> result;
    CompareCode code{};
    bool encoded = false;
    if (requested != Device::cpu) {
#if defined(CXC_GPU_CUDA)
        const auto batch = cuda({ir});
        if (batch && batch.value.size() == 1 &&
            batch.value[0].status == CompareStatus::ok && batch.value[0].size != 0) {
            code = batch.value[0];
            encoded = true;
            result.used = Device::gpu;
        } else if (requested == Device::gpu) {
            result.error = batch.error.empty() ? "CUDA comparison encoding failed" : batch.error;
            return result;
        }
#else
        if (requested == Device::gpu) {
            result.error = "CUDA comparison encoding is unavailable";
            return result;
        }
#endif
    }
    if (!encoded) code = cpu(ir);
    if (code.status != CompareStatus::ok || !code.size) {
        result.error = "Integer comparison encoding failed";
        return result;
    }
    return package_elf(symbol, arm, code.bytes, code.size, result.used);
}
}

Outcome<Bytes> compile_elf_lowir_leaf(const lowir::Program& program,
                                     lowir::SymbolId symbol, Device requested) {
    Outcome<Bytes> result;
    if (symbol >= program.symbols.size()) {
        result.error = "Unknown LowIR function symbol";
        return result;
    }
    const auto& entry = program.symbols[symbol];
    if (entry.kind != lowir::SymbolKind::FunctionDefinition || !entry.name ||
        entry.name >= program.names.size()) {
        result.error = "A named LowIR function definition is required";
        return result;
    }
    if (entry.metadata.role != ir_model::SR_NONE ||
        (entry.metadata.binding != ir_model::SBM_DEFAULT && entry.metadata.binding != ir_model::SBM_STRONG) ||
        entry.metadata.visibility != ir_model::SV_DEFAULT) {
        result.error = "ELF leaf emission requires an ordinary externally visible function";
        return result;
    }
    const std::string name(program.spelling(entry.name), program.names.length(entry.name));
    if (!valid_symbol(name)) {
        result.error = "Expected an ordinary C function identifier";
        return result;
    }
    if (requested != Device::cpu && requested != Device::gpu && requested != Device::automatic) {
        result.error = "Unknown encoding device";
        return result;
    }
    if (program.target != target_model::Target::Linux &&
        program.target != target_model::Target::AArch64Linux) {
        result.error = "ELF output requires a supported Linux target profile";
        return result;
    }
    const auto leaf = ::gpu_compile::describe_leaf(program, symbol);
    const bool x86 = leaf.target == ::gpu_compile::Target::X86_64 && leaf.abi == ::gpu_compile::Abi::SysV;
    const bool arm = leaf.target == ::gpu_compile::Target::AArch64 && leaf.abi == ::gpu_compile::Abi::AAPCS64;
    if (leaf.status != ::gpu_compile::LeafStatus::Ok || (!x86 && !arm))
        return compile_elf_direct_forward_call(program, symbol, requested);
    if (leaf.kind == ::gpu_compile::LeafKind::IntegerBlock) {
        Device used = Device::cpu;
        const auto codes = ::gpu_compile::encode_integer_block_batch({leaf.integer_block}, requested, used, result.error);
        result.used = used;
        if (!result.error.empty()) return result;
        if (codes.size() != 1 || codes[0].status != ::gpu_compile::Status::Ok || !codes[0].size) {
            result.error = "Integer block encoding failed";
            return result;
        }
        return package_elf(name, arm, codes[0].bytes, codes[0].size, used);
    }
    if (x86 && leaf.kind == ::gpu_compile::LeafKind::IntegerCompareSelect) {
        const auto& ir = leaf.integer_compare_select;
        CompareCode code{};
        if (requested != Device::cpu) {
#if defined(CXC_GPU_CUDA)
            if (encode_integer_compare_select_batch_cuda(&ir, &code, 1) == CompareStatus::ok &&
                code.status == CompareStatus::ok && code.size) {
                result.used = Device::gpu;
            } else if (requested == Device::gpu) {
                result.error = "CUDA comparison encoding failed";
                return result;
            }
#else
            if (requested == Device::gpu) {
                result.error = "CUDA comparison encoding is unavailable";
                return result;
            }
#endif
        }
        if (result.used == Device::cpu) code = encode_integer_compare_select(ir);
        if (code.status != CompareStatus::ok || !code.size) {
            result.error = "Integer compare-select encoding failed";
            return result;
        }
        return package_elf(name, false, code.bytes, code.size, result.used);
    }
    if (arm && leaf.kind == ::gpu_compile::LeafKind::Aarch64CompareSelect) {
        return encode_compare(name, true, leaf.aarch64_compare_select, requested,
            [](const Aarch64CompareSelectIR& ir) { return encode_aarch64_compare_select(ir); }
#if defined(CXC_GPU_CUDA)
            , encode_aarch64_compare_select_batch_cuda
#endif
        );
    }
    if (arm && leaf.kind == ::gpu_compile::LeafKind::Aarch64CompareFourArgs) {
        return encode_compare(name, true, leaf.aarch64_compare_four_args, requested,
            [](const Aarch64CompareFourArgsIR& ir) { return encode_aarch64_compare_four_args(ir); }
#if defined(CXC_GPU_CUDA)
            , encode_aarch64_compare_four_args_batch_cuda
#endif
        );
    }
    result.error = "LowIR function is outside the supported integer leaf ABI subset";
    return result;
}
}
