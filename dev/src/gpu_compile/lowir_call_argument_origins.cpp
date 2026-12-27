#include "lowir_call_argument_origins.hpp"

#include <unordered_map>
#include <unordered_set>

namespace cxc { namespace gpu_compile {
namespace {

using RowMap = std::unordered_map<lowir::TempId, const LowirPointerOriginRow*>;
using FunctionRows = std::unordered_map<lowir::SymbolId, RowMap>;

FunctionRows index_pointer_facts(const std::vector<LowirFunctionPointerOrigins>& facts)
{
    FunctionRows result;
    // Ambiguous duplicate rows must not produce a definitive fact.
    for (const auto& function : facts) {
        // try_emplace returns the existing or newly inserted node; repeated
        // function rows merge, and an empty RowMap owns no allocated nodes.
        auto indexed = result.try_emplace(function.function, RowMap{});
        auto& rows = indexed.first->second;
        for (const auto& row : function.facts.rows) {
            auto inserted = rows.emplace(row.temp, &row);
            if (!inserted.second) inserted.first->second = nullptr;
        }
    }
    return result;
}

void append_argument(LowirCallArgumentOrigins& result, const LowirCallEdge& edge,
                     const lowir::Program& program, const lowir::FunctionBody& body, const lowir::Instruction& call,
                     std::uint32_t ordinal, const FunctionRows& facts,
                     const lowir::Signature* signature)
{
    LowirCallArgumentOrigin row;
    row.caller = edge.caller;
    row.callee = edge.callee;
    row.instruction = edge.instruction;
    row.target_kind = edge.target_kind;
    row.ordinal = ordinal;
    row.location = body.location_of(call);
    row.argument = body.operands[static_cast<std::size_t>(call.extra_first) + ordinal];

    if (row.argument.is(lowir::ValueKind::Temp)) {
        row.temp = row.argument.index;
        if (row.temp >= body.temps.size()) {
            row.kind = CallArgumentOriginKind::unsupported;
        } else if (!body.temps[row.temp].type.is_pointer()) {
            row.kind = CallArgumentOriginKind::non_pointer;
            row.unknown = false;
        } else {
            row.kind = CallArgumentOriginKind::pointer_temp;
            const auto function = facts.find(edge.caller);
            if (function != facts.end()) {
                const auto found = function->second.find(row.temp);
                if (found != function->second.end() && found->second) {
                    row.origins = found->second->origins;
                    row.unknown = found->second->unknown || row.origins.empty();
                }
            }
        }
    } else if (row.argument.is(lowir::ValueKind::Symbol) && signature &&
               row.argument.index < program.symbols.size() &&
               lowir::is_global_kind(program.symbols[row.argument.index].kind) &&
               (ordinal >= signature->parameter_count || program.parameters_of(*signature)[ordinal].type.is_pointer())) {
        row.kind = CallArgumentOriginKind::pointer_global;
        row.origins.push_back({PointerOriginKind::global, row.argument.index});
        row.unknown = false;
    } else if (row.argument.is(lowir::ValueKind::Slot)) {
        // A slot operand denotes storage, and is not a pointer temporary.
        row.kind = CallArgumentOriginKind::unsupported;
    } else if (signature) {
        // Literal and symbol operands have no caller-local temporary origin.
        // Retain the operand so consumers can inspect its representation.
        row.kind = CallArgumentOriginKind::unknown;
    }
    result.arguments.push_back(std::move(row));
}

} // namespace

LowirCallArgumentOrigins analyze_lowir_call_argument_origins(
    const lowir::Program& program,
    const std::vector<LowirFunctionPointerOrigins>& pointer_facts)
{
    LowirCallArgumentOrigins result;
    const auto facts = index_pointer_facts(pointer_facts);
    const auto graph = build_lowir_call_graph(program);
    for (const auto& edge : graph.edges) {
        const auto& symbol = program.symbols[edge.caller];
        const auto& body = *program.functions[symbol.detail].body;
        const auto& call = body.instructions[edge.instruction];
        auto issue = [&](CallArgumentShapeIssue shape) {
            LowirCallArgumentIssue entry;
            entry.caller = edge.caller;
            entry.callee = edge.callee;
            entry.instruction = edge.instruction;
            entry.issue = shape;
            entry.location = body.location_of(call);
            result.issues.push_back(entry);
        };

        const auto* signature = program.call_boundary(call);
        if (!signature) issue(CallArgumentShapeIssue::missing_signature);
        const std::size_t first = call.extra_first;
        const std::size_t count = call.extra_count;
        if (count && (first > body.operands.size() || count > body.operands.size() - first)) {
            issue(CallArgumentShapeIssue::invalid_operand_range);
            continue;
        }
        // call_boundary supplies the real signature for direct and indirect
        // calls. The operand list contains the actual arguments, including
        // unnamed variadic arguments. Never fabricate missing operands.
        if (signature && (count < signature->parameter_count ||
            (signature->boundary.arity != ir_model::CAM_VARIADIC && count != signature->parameter_count)))
            issue(CallArgumentShapeIssue::argument_count_mismatch);
        for (std::uint32_t ordinal = 0; ordinal < count; ++ordinal)
            append_argument(result, edge, program, body, call, ordinal, facts, signature);
    }
    return result;
}

} } // namespace cxc::gpu_compile
