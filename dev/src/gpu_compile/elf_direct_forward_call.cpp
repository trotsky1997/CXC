// SPDX-License-Identifier: Apache-2.0
#include "elf_direct_forward_call.hpp"
#include "direct_call_codegen.hpp"
#if defined(CXC_GPU_CUDA)
#include "direct_call_cuda.hpp"
#endif
#include "native/object/elf_object.h"
#include "aarch64/link.h"

#include <algorithm>
#include <string>

namespace cxc::gpu_compile {
namespace {
using Bytes = std::vector<std::uint8_t>;
using namespace native::object;

Outcome<Bytes> unavailable(std::string error) {
    Outcome<Bytes> result;
    result.error = std::move(error);
    return result;
}

std::string object_name(const lowir::Program& program, const lowir::Symbol& symbol) {
    const auto id = symbol.metadata.object ? symbol.metadata.object : symbol.name;
    if (!id || id >= program.names.size()) return {};
    const std::string name(program.spelling(id), program.names.length(id));
    const auto letter = [](unsigned char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
    };
    if (name.empty() || name.size() > 1024 || !letter(name.front()) ||
        !std::all_of(name.begin() + 1, name.end(), [&](unsigned char c) {
            return letter(c) || (c >= '0' && c <= '9');
        })) return {};
    return name;
}

bool ordinary_symbol(const lowir::Symbol& symbol) {
    return symbol.metadata.role == ir_model::SR_NONE &&
        (symbol.metadata.binding == ir_model::SBM_DEFAULT ||
         symbol.metadata.binding == ir_model::SBM_STRONG) &&
        symbol.metadata.visibility == ir_model::SV_DEFAULT;
}

bool scalar(lowir::Type type) {
    using K = lowir::TypeKind;
    return type.kind() == K::I32 || type.kind() == K::U32 || type.kind() == K::I64 ||
        (type.is_pointer() && type.pointer_bytes() == 8);
}

bool register_signature(const lowir::Program& program, const lowir::Signature& signature,
                        std::size_t max_parameters) {
    if (signature.boundary.arity != ir_model::CAM_FIXED ||
        signature.boundary.unwind != ir_model::CUM_NO ||
        signature.boundary.returns == ir_model::CRM_NORETURN ||
        (!signature.result.is_void() && !scalar(signature.result)) ||
        signature.parameter_count > max_parameters ||
        signature.first_parameter > program.parameters.size() ||
        signature.parameter_count > program.parameters.size() - signature.first_parameter)
        return false;
    for (std::uint32_t i = 0; i < signature.parameter_count; ++i) {
        const auto& parameter = program.parameters[signature.first_parameter + i];
        if (parameter.pass != ir_model::PPM_DIRECT || !scalar(parameter.type)) return false;
    }
    return true;
}

bool matching_types(const lowir::Program& program, const lowir::Signature& a,
                    const lowir::Signature& b) {
    if (a.result != b.result || a.parameter_count != b.parameter_count) return false;
    for (std::uint32_t i = 0; i < a.parameter_count; ++i)
        if (program.parameters[a.first_parameter + i].type !=
            program.parameters[b.first_parameter + i].type) return false;
    return true;
}
}

Outcome<Bytes> compile_elf_direct_forward_call(const lowir::Program& program,
                                               lowir::SymbolId symbol, Device requested) {
    const bool arm = program.target == target_model::Target::AArch64Linux;
    if (!arm && program.target != target_model::Target::Linux)
        return unavailable("ELF forwarding requires Linux x86-64 or AArch64");
    if (symbol >= program.symbols.size()) return unavailable("Unknown forwarding function");
    const auto& wrapper = program.symbols[symbol];
    const auto wrapper_name = object_name(program, wrapper);
    if (wrapper.kind != lowir::SymbolKind::FunctionDefinition ||
        !ordinary_symbol(wrapper) || wrapper_name.empty() ||
        wrapper.detail >= program.functions.size())
        return unavailable("An ordinary external function definition is required");

    const auto& function = program.functions[wrapper.detail];
    if (!function.body || function.signature >= program.signatures.size())
        return unavailable("Missing forwarding function body or signature");
    const auto& signature = program.signatures[function.signature];
    const unsigned register_count = arm ? 8 : 6;
    if (!register_signature(program, signature, register_count))
        return unavailable("Forwarding requires fixed register-only scalar arguments and no-unwind boundary");
    const auto& body = *function.body;
    if (body.layout.size() != 1 || !body.slots.empty() || !body.code_labels.empty() ||
        body.parameter_count != signature.parameter_count ||
        body.layout.front() >= body.blocks.size())
        return unavailable("Forwarding requires one ordinary call-and-return block");
    const auto& block = body.blocks[body.layout.front()];
    if (block.first == block.last || block.first >= body.instructions.size() ||
        block.last >= body.instructions.size())
        return unavailable("Missing forwarding call or return");
    const auto& call = body.instructions[block.first];
    const auto& result = body.instructions[block.last];
    if (call.op != lowir::Opcode::Call || call.sub != 0 || call.next != block.last ||
        result.op != lowir::Opcode::Return || result.next != lowir::kNoId ||
        !call.ops[0].is(lowir::ValueKind::Symbol))
        return unavailable("Forwarding requires a direct call followed by return");
    const auto callee_id = call.ops[0].index;
    if (callee_id >= program.symbols.size() || callee_id == symbol)
        return unavailable("A distinct explicit callee identity is required");
    const auto& callee = program.symbols[callee_id];
    const auto callee_name = object_name(program, callee);
    if (!lowir::is_function_kind(callee.kind) || !ordinary_symbol(callee) ||
        callee_name.empty() || callee_name == wrapper_name ||
        callee.detail >= program.functions.size())
        return unavailable("Callee lacks a supported named ABI boundary");
    const auto& callee_function = program.functions[callee.detail];
    if (callee_function.signature >= program.signatures.size())
        return unavailable("Missing explicit callee signature");
    const auto& callee_signature = program.signatures[callee_function.signature];
    const auto* boundary = program.call_boundary(call);
    if (!boundary || !register_signature(program, callee_signature, register_count) ||
        !register_signature(program, *boundary, register_count) ||
        !matching_types(program, signature, callee_signature) ||
        !matching_types(program, signature, *boundary))
        return unavailable("Forwarding caller, callee and call site ABI must agree");

    if (call.type != signature.result || result.type != signature.result ||
        call.extra_count != signature.parameter_count ||
        (call.extra_count && (call.extra_first > body.operands.size() ||
        call.extra_count > body.operands.size() - call.extra_first)))
        return unavailable("Forwarded argument and result types must agree");
    for (std::uint32_t i = 0; i < call.extra_count; ++i) {
        const auto value = body.operands[call.extra_first + i];
        if (!value.is(lowir::ValueKind::Temp) || value.index != i || i >= body.temps.size() ||
            body.temps[i].type != program.parameters[signature.first_parameter + i].type)
            return unavailable("Forwarding must preserve each argument in order");
    }
    if (signature.result.is_void()) {
        if (call.result != lowir::kNoId || !result.ops[0].is(lowir::ValueKind::None))
            return unavailable("Void forwarding must return without a value");
    } else if (call.result >= body.temps.size() ||
               !result.ops[0].is(lowir::ValueKind::Temp) ||
               result.ops[0].index != call.result ||
               body.temps[call.result].type != signature.result ||
               body.temps[call.result].def != block.first) {
        return unavailable("Forwarding must return the direct call result");
    }

    const auto target = arm ? ::gpu_compile::Target::AArch64 : ::gpu_compile::Target::X86_64;
    const auto abi = arm ? ::gpu_compile::Abi::AAPCS64 : ::gpu_compile::Abi::SysV;
    Device used = Device::cpu;
    DirectCallCode code;
    if (requested == Device::gpu || requested == Device::automatic) {
#if defined(CXC_GPU_CUDA)
        std::string error;
        auto batch = encode_direct_call_batch_gpu({{target, abi, callee_id}}, error);
        if (error.empty() && batch.size() == 1 && batch[0].status == DirectCallStatus::ok) {
            code = std::move(batch[0]);
            used = Device::gpu;
        } else if (requested == Device::gpu) {
            return unavailable(error.empty() ? "CUDA direct-call encoding failed" : std::move(error));
        }
#else
        if (requested == Device::gpu) return unavailable("CUDA direct-call encoding is unavailable");
#endif
    }
    if (used == Device::cpu) code = encode_direct_call_cpu(target, abi, callee_id);
    if (code.status != DirectCallStatus::ok || code.bytes.empty() || code.relocations.size() != 1)
        return unavailable("Direct-call machine code emission failed");

    ObjectFile object;
    if (arm) object.architecture = target_model::Architecture::AArch64;
    const auto section = object.add_section(".text", SectionKind::Text, 16);
    Symbol definition{};
    definition.name = object.add_string(wrapper_name);
    definition.section = section;
    definition.size = code.bytes.size();
    definition.binding = Binding::Global;
    definition.type = SymbolType::Function;
    object.add_symbol(definition);
    Symbol reference{};
    reference.name = object.add_string(callee_name);
    reference.binding = Binding::Global;
    reference.type = SymbolType::Function;
    const auto external = object.add_symbol(reference);
    const auto& location = code.relocations.front();
    auto& text = object.sections[section];
    text.bytes = std::move(code.bytes);
    text.size = text.bytes.size();
    text.relocations.push_back({location.offset, arm ? static_cast<std::uint32_t>(aarch64::Call26) :
        static_cast<std::uint32_t>(R_X86_64_PLT32), external, location.addend});
    Outcome<Bytes> output;
    output.used = used;
    encode_elf_object(object, output.value);
    if (output.value.empty()) output.error = "ELF forwarding object emission failed";
    return output;
}
}
