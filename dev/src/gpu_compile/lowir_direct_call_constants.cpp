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

// A direct literal has no temporary whose propagation can establish its
// value. Use only a known named parameter boundary to interpret its bits.
ConstFact integer_literal_fact(const lowir::Program& program, const lowir::FunctionBody& body,
                               const lowir::Signature* signature, lowir::InstId call,
                               std::uint32_t ordinal, lowir::Value argument)
{
    if (argument.index >= body.literals.size()) return {ConstState::invalid, {}};
    if (!signature || ordinal >= signature->parameter_count) return {};
    const std::size_t first = signature->first_parameter;
    if (first > program.parameters.size() ||
        signature->parameter_count > program.parameters.size() - first)
        return {ConstState::invalid, {}};
    const auto kind = program.parameters[first + ordinal].type.kind();
    unsigned width = 0;
    switch (kind) {
    case lowir::TypeKind::I8: case lowir::TypeKind::U8: width = 8; break;
    case lowir::TypeKind::I16: case lowir::TypeKind::U16: width = 16; break;
    case lowir::TypeKind::I32: case lowir::TypeKind::U32: width = 32; break;
    case lowir::TypeKind::I64: width = 64; break;
    default: return {ConstState::unsupported, {}};
    }
    // Do not guess if an explicit passed-view fact conflicts with the
    // named parameter type or describes an aggregate ABI.
    for (const auto& fact : body.argument_facts) {
        if (fact.call != call || fact.argument != ordinal) continue;
        if ((fact.type() != lowir::TypeKind::Void && fact.type() != kind) ||
            fact.classes != 0 || fact.shape().element != ir_model::AggregateElement::None)
            return {ConstState::unsupported, {}};
    }
    const auto& literal = body.literals[argument.index];
    // LowIR integer_literal(int64_t) sign-extends the *bit pattern*
    // to its 128-bit carrier, including unsigned i64 high-bit values.
    // Both the zero-high representation and canonical sign extension
    // denote the same low 64 bits at the supported named boundary.
    // Other high words are outside this bounded literal observation.
    const bool sign_extended = literal.high == ~std::uint64_t(0) && (literal.low >> 63) != 0;
    if (literal.high != 0 && !sign_extended) return {ConstState::unsupported, {}};
    const std::uint64_t mask = width == 64 ? ~std::uint64_t(0) : (std::uint64_t(1) << width) - 1;
    return {ConstState::known, literal.low & mask};
}

ConstFact argument_fact(const lowir::Program& program, const lowir::FunctionBody& body,
                        const lowir::Signature* signature, lowir::InstId call,
                        std::uint32_t ordinal, lowir::Value argument, const ConstPropResult* facts)
{
    if (argument.is(lowir::ValueKind::Integer))
        return integer_literal_fact(program, body, signature, call, ordinal, argument);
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
            row.fact = argument_fact(program, body, signature, edge.instruction, ordinal, row.argument, caller);
            result.arguments.push_back(row);
        }
    }
    return result;
}

} } // namespace cxc::gpu_compile
