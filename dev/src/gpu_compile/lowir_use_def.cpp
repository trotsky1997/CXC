#include "lowir_use_def.hpp"

#include <limits>
#include <string>

namespace cxc { namespace gpu_compile {
namespace {

bool append_temp_operand(const lowir::Value& value, UseDefInput& input) {
    if (!value.is(lowir::ValueKind::Temp)) return true;
    if (value.index >= use_def_unresolved) return false;
    input.operands.push_back(value.index);
    return true;
}

bool append_instruction_operands(const lowir::FunctionBody& body,
                                 const lowir::Instruction& inst,
                                 UseDefInput& input) {
    // LowIR stores the first three operands inline and the remainder in the
    // body's shared operand stream. Preserve operand order, including phi's
    // alternating block/value pairs; block operands are filtered as non-temps.
    for (const auto& value : inst.ops)
        if (!append_temp_operand(value, input)) return false;
    if (inst.extra_first > body.operands.size() ||
        inst.extra_count > body.operands.size() - inst.extra_first) return false;
    for (std::uint32_t i = 0; i < inst.extra_count; ++i)
        if (!append_temp_operand(body.operands[inst.extra_first + i], input)) return false;
    return true;
}

} // namespace

Outcome<LowirUseDef> lower_use_def(const lowir::FunctionBody& body) {
    Outcome<LowirUseDef> out;
    out.used = Device::cpu;
    auto& lowered = out.value;
    lowered.value_count = body.temps.size();

    if (body.temps.size() > use_def_unresolved || body.parameter_count > body.temps.size()) {
        out.error = "LowIR temporary or parameter count exceeds use-def index range";
        return out;
    }
    lowered.parameter_ids.reserve(body.parameter_count);
    for (std::uint32_t i = 0; i < body.parameter_count; ++i)
        lowered.parameter_ids.push_back(i);

    std::size_t placed_count = 0;
    for (const auto block_id : body.layout) {
        if (block_id >= body.blocks.size()) {
            out.error = "LowIR layout contains an out-of-range block id";
            return out;
        }
        const auto& block = body.blocks[block_id];
        auto id = block.first;
        while (id != lowir::kNoId) {
            if (id >= body.instructions.size() || placed_count >= use_def_unresolved) {
                out.error = "LowIR block instruction chain is invalid or too large";
                return out;
            }
            const auto& inst = body.instructions[id];
            lowered.instruction_ids.push_back(id);
            if (inst.result != lowir::kNoId && inst.result >= body.temps.size()) {
                out.error = "LowIR instruction result is outside the temporary table";
                return out;
            }
            lowered.input.definitions.push_back(inst.result == lowir::kNoId
                ? use_def_unresolved : inst.result);
            if (!append_instruction_operands(body, inst, lowered.input)) {
                out.error = "LowIR instruction operand range or temporary id is invalid";
                return out;
            }
            lowered.input.operand_offsets.push_back(
                static_cast<std::uint32_t>(lowered.input.operands.size()));
            ++placed_count;
            if (id == block.last) break;
            id = inst.next;
        }
    }

    // Offsets are CSR boundaries, so prepend the initial zero after gathering
    // each instruction's end. Empty bodies still have the one zero boundary.
    lowered.input.operand_offsets.insert(lowered.input.operand_offsets.begin(), 0);
    if (lowered.input.operands.size() >= use_def_unresolved) {
        out.error = "LowIR use-def operand stream exceeds 32-bit index range";
        return out;
    }
    std::string error;
    if (!valid_use_def_input(lowered.input, lowered.value_count, error)) {
        out.error = error;
        return out;
    }
    return out;
}

} } // namespace cxc::gpu_compile
