#include "lowir_integer_faults.hpp"

#include <limits>
#include <optional>
#include <utility>

namespace cxc { namespace gpu_compile {
namespace {

unsigned integer_width(lowir::Type type)
{
    switch (type.kind()) {
    case lowir::TypeKind::I8: case lowir::TypeKind::U8: return 8;
    case lowir::TypeKind::I16: case lowir::TypeKind::U16: return 16;
    case lowir::TypeKind::I32: case lowir::TypeKind::U32: return 32;
    case lowir::TypeKind::I64: return 64;
    default: return 0;
    }
}

std::uint64_t width_mask(unsigned width)
{
    return width == 64 ? std::numeric_limits<std::uint64_t>::max()
                       : (std::uint64_t{1} << width) - 1;
}

IntegerOperandEvidence operand_evidence(const lowir::FunctionBody& body,
    const ConstPropResult& constants, lowir::Value value, lowir::Type type,
    unsigned width)
{
    const auto mask = width_mask(width);
    if (value.is(lowir::ValueKind::Integer)) {
        if (value.index >= body.literals.size()) return {};
        const auto& literal = body.literals[value.index];
        // LowIR literals may be zero extended or sign extended. Reject
        // significant bits outside the requested width.
        const auto bits = literal.low & mask;
        const bool zero_extended = literal.high == 0 && literal.low == bits;
        const bool negative = (bits & (std::uint64_t{1} << (width - 1))) != 0;
        const bool sign_extended = negative && literal.high == UINT64_MAX &&
            literal.low == (bits | ~mask);
        if (!zero_extended && !sign_extended) return {};
        return {IntegerEvidenceKind::literal, bits};
    }
    if (!value.is(lowir::ValueKind::Temp) || value.index >= body.temps.size() ||
        body.temps[value.index].type != type) return {};
    if (!constants.converged || constants.limit_reached || !constants ||
        value.index >= constants.temps.size()) return {};
    const auto& fact = constants.temps[value.index];
    if (fact.state != ConstState::known || !fact.value) return {};
    // Constant facts use the evaluator's integer bits at the temporary type.
    const auto bits = *fact.value;
    if ((bits & ~mask) != 0 &&
        !((bits & (std::uint64_t{1} << (width - 1))) && (bits | mask) == UINT64_MAX))
        return {};
    return {IntegerEvidenceKind::constant_fact, bits & mask};
}

bool relevant(lowir::BinaryOp op)
{
    using B = lowir::BinaryOp;
    switch (op) {
    case B::Div: case B::Mod: case B::UDiv: case B::UMod:
    case B::Shl: case B::Shr: case B::UShr: return true;
    default: return false;
    }
}

std::optional<IntegerFaultKind> classify(lowir::BinaryOp op, unsigned width,
    IntegerOperandEvidence lhs, IntegerOperandEvidence rhs)
{
    if (rhs.kind == IntegerEvidenceKind::unknown) return std::nullopt;
    using B = lowir::BinaryOp;
    using F = IntegerFaultKind;
    switch (op) {
    case B::Div: case B::Mod:
        if (rhs.bits == 0) return F::divide_by_zero;
        if (lhs.kind != IntegerEvidenceKind::unknown &&
            lhs.bits == (std::uint64_t{1} << (width - 1)) && rhs.bits == width_mask(width))
            return F::signed_divide_overflow;
        break;
    case B::UDiv: case B::UMod:
        if (rhs.bits == 0) return F::divide_by_zero;
        break;
    case B::Shl: case B::Shr: case B::UShr:
        if (rhs.bits >= width) return F::shift_count_outside_width;
        break;
    default: break;
    }
    return std::nullopt;
}

} // namespace

std::vector<LowirIntegerFault> lowir_integer_faults(
    const lowir::Program& program, const lowir::FunctionBody& body,
    const ConstPropResult& constants)
{
    std::vector<LowirIntegerFault> result;
    for (const auto block : body.layout) {
        if (block >= body.blocks.size()) continue;
        const auto& list = body.blocks[block];
        // The instruction count bounds traversal even for a malformed cycle.
        std::size_t remaining = body.instructions.size();
        for (auto id = list.first; id != lowir::kNoId && id < body.instructions.size() && remaining--; ) {
            const auto& inst = body.instructions[id];
            const auto width = integer_width(inst.type);
            if (inst.op == lowir::Opcode::Binary && width != 0 && !inst.flags && !inst.extra_count &&
                inst.ops[2].is(lowir::ValueKind::None)) {
                const auto op = static_cast<lowir::BinaryOp>(inst.sub);
                if (relevant(op)) {
                    const auto lhs = operand_evidence(body, constants, inst.ops[0], inst.type, width);
                    const auto rhs = operand_evidence(body, constants, inst.ops[1], inst.type, width);
                    if (const auto kind = classify(op, width, lhs, rhs)) {
                        LowirIntegerFault row;
                        row.kind = *kind;
                        row.block = block;
                        row.instruction = id;
                        row.width = static_cast<std::uint8_t>(width);
                        row.lhs = lhs;
                        row.rhs = rhs;
                        if (inst.location == 0 || inst.location <= body.locations.size())
                            row.location = body.location_of(inst);
                        if (row.location.file && row.location.file < program.names.size())
                            row.source_file = program.spelling(row.location.file);
                        result.push_back(std::move(row));
                    }
                }
            }
            if (id == list.last) break;
            id = inst.next;
        }
    }
    return result;
}

} } // namespace cxc::gpu_compile
