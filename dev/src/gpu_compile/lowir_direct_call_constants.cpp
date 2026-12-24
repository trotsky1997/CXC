#include "lowir_direct_call_constants.hpp"
#include "gpu_compile/lowir_call_argument_origins.hpp"

#include <cstddef>
#include <unordered_map>

namespace cxc { namespace gpu_compile {
namespace {

using FactIndex = std::unordered_map<lowir::SymbolId, const ConstPropResult*>;

FactIndex index_facts(const std::vector<LowirFunctionConstProp>& facts)
{
    FactIndex index;
    for (const auto& function : facts) {
        const auto inserted = index.emplace(function.function, &function.facts);
        if (!inserted.second) inserted.first->second = nullptr;
    }
    return index;
}

ConstFact argument_fact(const lowir::FunctionBody& body, lowir::Value argument,
                        const ConstPropResult* facts)
{
    if (!argument.is(lowir::ValueKind::Temp)) return {};
    const auto temp = argument.index;
    if (temp >= body.temps.size()) return {ConstState::invalid, {}};
    if (body.temps[temp].type.is_pointer()) return {ConstState::unsupported, {}};
    if (!facts || !static_cast<bool>(*facts) || !facts->converged ||
        facts->limit_reached || temp >= facts->temps.size()) return {};
    const auto& fact = facts->temps[temp];
    if (fact.state == ConstState::known && fact.value) return fact;
    // Never propagate a value attached to a non-known state.
    return {fact.state == ConstState::known ? ConstState::unknown : fact.state, {}};
}

} // namespace

LowirDirectCallConstants analyze_lowir_direct_call_constants(
    const lowir::Program& program,
    const std::vector<LowirFunctionConstProp>& caller_facts)
{
    LowirDirectCallConstants result;
    const auto facts = index_facts(caller_facts);
    const auto graph = build_lowir_call_graph(program);
    for (const auto& edge : graph.edges) {
        if (edge.target_kind == LowirCallTargetKind::indirect) continue;
        const auto& symbol = program.symbols[edge.caller];
        const auto& body = *program.functions[symbol.detail].body;
        const auto& call = body.instructions[edge.instruction];
        const auto location = body.location_of(call);
        auto issue = [&](CallArgumentShapeIssue shape) {
            result.issues.push_back({edge.caller, edge.callee, edge.instruction, shape, location});
        };
        const auto* signature = program.call_boundary(call);
        if (!signature) issue(CallArgumentShapeIssue::missing_signature);
        const std::size_t first = call.extra_first;
        const std::size_t count = call.extra_count;
        if (count && (first > body.operands.size() || count > body.operands.size() - first)) {
            issue(CallArgumentShapeIssue::invalid_operand_range);
            continue;
        }
        if (signature && (count < signature->parameter_count ||
            (signature->boundary.arity != ir_model::CAM_VARIADIC && count != signature->parameter_count)))
            issue(CallArgumentShapeIssue::argument_count_mismatch);

        const auto found = facts.find(edge.caller);
        const auto* caller = found == facts.end() ? nullptr : found->second;
        for (std::uint32_t ordinal = 0; ordinal < count; ++ordinal) {
            LowirDirectCallConstant row;
            row.caller = edge.caller;
            row.callee = edge.callee;
            row.instruction = edge.instruction;
            row.target_kind = edge.target_kind;
            row.ordinal = ordinal;
            row.location = location;
            row.argument = body.operands[first + ordinal];
            if (row.argument.is(lowir::ValueKind::Temp)) row.temp = row.argument.index;
            row.fact = argument_fact(body, row.argument, caller);
            result.arguments.push_back(row);
        }
    }
    return result;
}

} } // namespace cxc::gpu_compile
