#include "gpu_compile/lowir_literal_fold_rewrite.hpp"
#include "lowir/builder.h"

#include <cstdint>
#include <limits>

namespace cxc { namespace gpu_compile {
namespace {

bool signed_type(lowir::TypeKind kind)
{
    return kind == lowir::TypeKind::I8 || kind == lowir::TypeKind::I16 ||
        kind == lowir::TypeKind::I32 || kind == lowir::TypeKind::I64;
}

// The planner treats ordinary arithmetic as width-masked. Conservatively
// reject signed overflow for signed result types before changing the IR.
bool safe_arithmetic(const lowir::Instruction& inst, const FoldInput& input,
    std::uint64_t value)
{
    if (!signed_type(inst.type.kind())) return true;
    switch (static_cast<lowir::BinaryOp>(inst.sub)) {
    case lowir::BinaryOp::Add:
    case lowir::BinaryOp::Sub:
    case lowir::BinaryOp::Mul:
    case lowir::BinaryOp::Shl: {
        FoldInput checked = input;
        checked.is_signed = true;
        const auto result = fold_scalar(checked);
        return result.status == FoldStatus::folded && result.value == value;
    }
    default:
        return true;
    }
}

// LowIR integer literals use the builder's signed 64-bit construction
// convention. Convert the result without an out-of-range unsigned cast.
std::int64_t literal_number(std::uint64_t value, FoldWidth width, bool is_signed)
{
    const unsigned bits = static_cast<unsigned>(width);
    const std::uint64_t mask = bits == 64 ? ~std::uint64_t(0) : (std::uint64_t(1) << bits) - 1;
    value &= mask;
    if (is_signed && (value & (std::uint64_t(1) << (bits - 1)))) {
        return -1 - static_cast<std::int64_t>((~value) & mask);
    }
    // Unsigned supported types have at most 32 bits. I64 bit patterns
    // with their top bit set use the signed branch above.
    return static_cast<std::int64_t>(value);
}

bool supported_instruction(const lowir::FunctionBody& body, lowir::InstId id)
{
    if (id >= body.instructions.size()) return false;
    const auto& inst = body.instructions[id];
    if (inst.op != lowir::Opcode::Binary || inst.flags != 0) return false;
    for (unsigned i = 0; i != 2; ++i) {
        const auto operand = inst.ops[i];
        if (operand.kind != lowir::ValueKind::Integer || operand.index >= body.literals.size() ||
            body.literals[operand.index].high != 0) return false;
    }
    return true;
}

} // namespace

LowirLiteralFoldRewriteResult rewrite_lowir_literal_folds(lowir::FunctionBody& body, Device requested)
{
    LowirLiteralFoldRewriteResult out;
    const auto plan = plan_lowir_folds(body);
    const auto evaluated = fold_lowir(plan, requested);
    out.used = evaluated.used;
    out.fallback = requested == Device::automatic && evaluated.used == Device::cpu;
    if (!evaluated) {
        out.error = evaluated.error;
        return out;
    }
    if (evaluated.values.size() != plan.items.size()) {
        out.error = "Integer fold result count does not match the plan";
        return out;
    }

    // Check the complete correspondence before making any changes.
    for (std::size_t i = 0; i < plan.items.size(); ++i) {
        if (evaluated.values[i].instruction != plan.items[i].instruction) {
            out.error = "Integer fold result does not match the planned instruction";
            return out;
        }
    }

    for (std::size_t i = 0; i < plan.items.size(); ++i) {
        const auto& item = plan.items[i];
        const auto& result = evaluated.values[i];
        const auto id = item.instruction;
        if (!result.value || result.status != FoldStatus::folded ||
            !supported_instruction(body, id) ||
            !safe_arithmetic(body.instructions[id], item.input, *result.value)) {
            ++out.skipped;
            continue;
        }
        // Keep existing ids stable. Literal entries can be shared by other
        // instructions, so append a fresh entry and retain the original result
        // type, next link, debug location and temporary definition.
        if (body.literals.size() >= std::numeric_limits<std::uint32_t>::max()) {
            ++out.skipped;
            continue;
        }
        auto& inst = body.instructions[id];
        const auto number = literal_number(*result.value, item.input.width, signed_type(inst.type.kind()));
        const auto literal_id = static_cast<std::uint32_t>(body.literals.size());
        body.literals.push_back(lowir::integer_literal(number));
        auto operand = inst.ops[0];
        operand.index = literal_id;
        inst.op = lowir::Opcode::Const;
        inst.sub = 0;
        inst.ops[0] = operand;
        inst.ops[1] = lowir::Value{};
        ++out.rewritten;
    }
    return out;
}

} } // namespace cxc::gpu_compile
