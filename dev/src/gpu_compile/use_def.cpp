#include "use_def.hpp"
#include <string>
#include <unordered_set>

namespace cxc { namespace gpu_compile {

bool valid_use_def_input(const UseDefInput& input, std::size_t value_count, std::string& error) {
    error.clear();
    if (input.definitions.size() >= use_def_unresolved || input.operands.size() >= use_def_unresolved || value_count > use_def_unresolved) {
        error = "use-def input exceeds 32-bit index range"; return false;
    }
    if (input.operand_offsets.empty()) {
        if (!input.operands.empty() && input.operands.size() != input.definitions.size()) {
            error = "operand_offsets are required when instructions do not have exactly one operand"; return false;
        }
    } else {
        if (input.operand_offsets.size() != input.definitions.size() + 1 || input.operand_offsets.front() != 0 ||
            input.operand_offsets.back() != input.operands.size()) {
            error = "operand_offsets must span the operand stream once per instruction"; return false;
        }
        for (std::size_t i = 1; i < input.operand_offsets.size(); ++i)
            if (input.operand_offsets[i] < input.operand_offsets[i - 1]) {
                error = "operand_offsets must be nondecreasing"; return false;
            }
    }
    std::unordered_set<std::uint32_t> defined;
    for (const auto id : input.definitions) {
        if (id == use_def_unresolved) continue;
        if (id >= value_count) { error = "defined value id is out of range"; return false; }
        if (!defined.insert(id).second) { error = "SSA value has more than one definition"; return false; }
    }
    for (const auto id : input.operands)
        if (id >= value_count) { error = "operand value id is out of range"; return false; }
    return true;
}

namespace use_def_detail {
UseDefIndex assemble(const UseDefInput& input, const std::vector<std::uint32_t>& resolved) {
    UseDefIndex result;
    result.uses.reserve(input.operands.size());
    std::size_t instruction = 0;
    for (std::size_t i = 0; i < input.operands.size(); ++i) {
        if (input.operand_offsets.empty()) instruction = i;
        else while (instruction + 1 < input.operand_offsets.size() && i >= input.operand_offsets[instruction + 1]) ++instruction;
        result.uses.push_back({input.operands[i], static_cast<std::uint32_t>(instruction), resolved[i]});
    }
    result.use_offsets.assign(input.definitions.size() + 1, 0);
    for (const auto& use : result.uses)
        if (use.defining_instruction_id != use_def_unresolved) ++result.use_offsets[use.defining_instruction_id + 1];
    for (std::size_t i = 1; i < result.use_offsets.size(); ++i) result.use_offsets[i] += result.use_offsets[i - 1];
    result.use_indices.resize(result.use_offsets.back());
    auto cursor = result.use_offsets;
    for (std::size_t i = 0; i < result.uses.size(); ++i) {
        const auto owner = result.uses[i].defining_instruction_id;
        if (owner != use_def_unresolved) result.use_indices[cursor[owner]++] = static_cast<std::uint32_t>(i);
    }
    return result;
}
}

Outcome<UseDefIndex> use_def_cpu(const UseDefInput& input, std::size_t value_count) {
    Outcome<UseDefIndex> out; out.used = Device::cpu;
    if (!valid_use_def_input(input, value_count, out.error)) return out;
    std::vector<std::uint32_t> owners(value_count, use_def_unresolved), resolved(input.operands.size());
    for (std::size_t i = 0; i < input.definitions.size(); ++i)
        if (input.definitions[i] != use_def_unresolved) owners[input.definitions[i]] = static_cast<std::uint32_t>(i);
    for (std::size_t i = 0; i < input.operands.size(); ++i) resolved[i] = owners[input.operands[i]];
    out.value = use_def_detail::assemble(input, resolved);
    return out;
}

#ifndef CXC_GPU_CUDA
Outcome<UseDefIndex> use_def_gpu(const UseDefInput&, std::size_t) {
    Outcome<UseDefIndex> out; out.used = Device::gpu; out.error = "GPU backend unavailable"; return out;
}
#endif

Outcome<UseDefIndex> build_use_def(const UseDefInput& input, std::size_t value_count, Device requested) {
    if (requested == Device::cpu) return use_def_cpu(input, value_count);
    auto accelerated = use_def_gpu(input, value_count);
    if (requested == Device::gpu || accelerated) return accelerated;
    return use_def_cpu(input, value_count);
}
} }
