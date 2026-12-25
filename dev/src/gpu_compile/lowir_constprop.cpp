#include "lowir_constprop.hpp"

#include <limits>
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

std::uint64_t mask_for(unsigned width)
{
    return width == 64 ? ~std::uint64_t(0) : (std::uint64_t(1) << width) - 1;
}

ConstFact known(std::uint64_t bits, unsigned width)
{
    return {ConstState::known, bits & mask_for(width)};
}

ConstFact state(ConstState s) { return {s, std::nullopt}; }

ConstFact operand(const lowir::FunctionBody& body, lowir::Value value,
                  unsigned width, const std::vector<ConstFact>& temps,
                  bool accept_signed_carrier = false)
{
    if (value.kind == lowir::ValueKind::Integer) {
        if (value.index >= body.literals.size()) return state(ConstState::invalid);
        const auto& lit = body.literals[value.index];
        const bool canonical_carrier = accept_signed_carrier &&
            lit.high == ~std::uint64_t(0) && (lit.low >> 63) != 0;
        if (lit.high != 0 && !canonical_carrier) return state(ConstState::unsupported);
        return known(lit.low, width);
    }
    if (value.kind == lowir::ValueKind::Temp) {
        if (value.index >= temps.size()) return state(ConstState::invalid);
        if (integer_width(body.temps[value.index].type) != width)
            return state(ConstState::unsupported);
        return temps[value.index];
    }
    return state(ConstState::unsupported);
}

bool integer_neg(const lowir::Instruction& inst)
{
    return inst.op == lowir::Opcode::Unary &&
        inst.sub == static_cast<std::uint8_t>(lowir::UnaryOp::Neg);
}

// Arithmetic and bitwise operations wrap at the result width. Signedness is
// relevant only for the division, remainder and right-shift variants.
bool binary_input(const lowir::Instruction& inst, unsigned width,
                  std::uint64_t lhs, std::uint64_t rhs, FoldInput& input)
{
    input.width = static_cast<FoldWidth>(width);
    input.lhs = lhs;
    input.rhs = rhs;
    input.is_signed = false;
    switch (static_cast<lowir::BinaryOp>(inst.sub)) {
    case lowir::BinaryOp::Add: input.op = FoldOp::add; break;
    case lowir::BinaryOp::Sub: input.op = FoldOp::sub; break;
    case lowir::BinaryOp::Mul: input.op = FoldOp::mul; break;
    case lowir::BinaryOp::Div: input.op = FoldOp::div; input.is_signed = true; break;
    case lowir::BinaryOp::UDiv: input.op = FoldOp::div; break;
    case lowir::BinaryOp::Mod: input.op = FoldOp::rem; input.is_signed = true; break;
    case lowir::BinaryOp::UMod: input.op = FoldOp::rem; break;
    case lowir::BinaryOp::And: input.op = FoldOp::bit_and; break;
    case lowir::BinaryOp::Or: input.op = FoldOp::bit_or; break;
    case lowir::BinaryOp::Xor: input.op = FoldOp::bit_xor; break;
    case lowir::BinaryOp::Shl: input.op = FoldOp::shl; break;
    case lowir::BinaryOp::Shr: input.op = FoldOp::shr; input.is_signed = true; break;
    case lowir::BinaryOp::UShr: input.op = FoldOp::shr; break;
    default: return false;
    }
    return true;
}

ConstFact phi_fact(const lowir::FunctionBody& body, const lowir::Instruction& inst,
                   unsigned width, const std::vector<ConstFact>& temps)
{
    const std::size_t first = inst.extra_first, count = inst.extra_count;
    if (!count || count % 2 || first > body.operands.size() ||
        count > body.operands.size() - first) return state(ConstState::invalid);
    std::optional<std::uint64_t> common;
    bool unknown = false, disagree = false;
    for (std::size_t i = 0; i < count; i += 2) {
        auto value = body.operands[first + i];
        auto block = body.operands[first + i + 1];
        // Accept either ordering of the value and its predecessor block.
        if (value.kind == lowir::ValueKind::Block) std::swap(value, block);
        if (block.kind != lowir::ValueKind::Block || block.index >= body.blocks.size())
            return state(ConstState::invalid);
        const auto incoming = operand(body, value, width, temps);
        if (incoming.state == ConstState::invalid) return incoming;
        if (incoming.state == ConstState::unsupported) return incoming;
        if (!incoming.value) { unknown = true; continue; }
        if (!common) common = incoming.value;
        else if (*common != *incoming.value) disagree = true;
    }
    if (unknown || disagree || !common) return state(ConstState::unknown);
    return known(*common, width);
}

struct Pending {
    std::size_t index;
    FoldInput input;
};

} // namespace

ConstPropResult constprop_lowir(const lowir::FunctionBody& body,
                               Device requested, std::size_t max_rounds)
{
    ConstPropResult out;
    out.requested = requested;
    out.temps.resize(body.temps.size());
    out.instructions.reserve(body.instructions.size());
    for (std::size_t i = 0; i < body.instructions.size(); ++i) {
        const auto& inst = body.instructions[i];
        out.instructions.push_back({static_cast<lowir::InstId>(i), inst.result, {}});
    }

    // A result must refer back to its defining instruction. Parameters have
    // no defining instruction and remain unknown.
    auto publish = [&](std::size_t i, ConstFact fact) {
        auto& entry = out.instructions[i];
        entry.fact = fact;
        if (entry.result != lowir::kNoId && entry.result < out.temps.size() &&
            body.temps[entry.result].def == i) out.temps[entry.result] = fact;
    };
    auto valid_result = [&](std::size_t i) {
        const auto id = body.instructions[i].result;
        return id != lowir::kNoId && id < body.temps.size() && body.temps[id].def == i;
    };

    for (std::size_t i = 0; i < body.instructions.size(); ++i) {
        const auto& inst = body.instructions[i];
        const unsigned width = integer_width(inst.type);
        if (inst.op != lowir::Opcode::Const && inst.op != lowir::Opcode::Copy &&
            inst.op != lowir::Opcode::Binary && inst.op != lowir::Opcode::Phi && !integer_neg(inst)) {
            publish(i, state(ConstState::unsupported));
            continue;
        }
        if (!valid_result(i)) { publish(i, state(ConstState::invalid)); continue; }
        if (!width || inst.flags || integer_width(body.temps[inst.result].type) != width) {
            publish(i, state(ConstState::unsupported));
            continue;
        }
        if (inst.op == lowir::Opcode::Const || inst.op == lowir::Opcode::Copy)
            publish(i, operand(body, inst.ops[0], width, out.temps));
    }

    auto run_batch = [&](const std::vector<Pending>& pending, bool count_batch) {
        LowirFoldPlan plan;
        plan.items.reserve(pending.size());
        for (const auto& p : pending)
            plan.items.push_back({static_cast<lowir::InstId>(p.index), p.input});
        const auto result = fold_lowir(plan, requested);
        if (count_batch) ++out.fold_batches;
        if (!result) { out.error = result.error; return false; }
        if (result.values.size() != pending.size()) {
            out.error = "LowIR fold returned an unexpected result count";
            return false;
        }
        out.used = result.used;
        out.fallback = requested == Device::automatic && result.used == Device::cpu;
        for (std::size_t j = 0; j < pending.size(); ++j) {
            const auto& value = result.values[j];
            const auto i = pending[j].index;
            if (value.status == FoldStatus::folded && value.value)
                publish(i, known(*value.value, integer_width(body.instructions[i].type)));
            else if (value.status == FoldStatus::overflow) publish(i, state(ConstState::overflow));
            else publish(i, state(ConstState::invalid));
        }
        return true;
    };

    bool stage_used = false;
    for (std::size_t round = 0; round < max_rounds; ++round) {
        // Read one snapshot so instruction order cannot change the round count.
        const auto previous = out.temps;
        std::vector<std::pair<std::size_t, ConstFact>> updates;
        std::vector<Pending> pending;
        for (std::size_t i = 0; i < body.instructions.size(); ++i) {
            const auto& inst = body.instructions[i];
            if (!valid_result(i) || out.instructions[i].fact.state != ConstState::unknown) continue;
            const unsigned width = integer_width(inst.type);
            if (!width || inst.flags || integer_width(body.temps[inst.result].type) != width) continue;
            if (inst.op == lowir::Opcode::Const || inst.op == lowir::Opcode::Copy) {
                updates.push_back({i, operand(body, inst.ops[0], width, previous)});
            } else if (inst.op == lowir::Opcode::Phi) {
                updates.push_back({i, phi_fact(body, inst, width, previous)});
            } else if (integer_neg(inst)) {
                // Plain LowIR integer neg is modular at the result
                // width (opt::fold_unary computes 0-x). Reuse the
                // shared subtraction batch with unsigned bit semantics.
                // Flagged/unsupported types were excluded above.
                const auto a = operand(body, inst.ops[0], width, previous, true);
                if (a.state == ConstState::known && a.value)
                    pending.push_back({i, FoldInput{FoldOp::sub, static_cast<FoldWidth>(width),
                        false, 0, *a.value}});
                else if (a.state != ConstState::unknown && a.state != ConstState::known)
                    updates.push_back({i, state(a.state)});
            } else if (inst.op == lowir::Opcode::Binary) {
                FoldInput input;
                if (!binary_input(inst, width, 0, 0, input)) {
                    updates.push_back({i, state(ConstState::unsupported)});
                    continue;
                }
                const auto lhs = operand(body, inst.ops[0], width, previous);
                const auto rhs = operand(body, inst.ops[1], width, previous);
                if (lhs.state == ConstState::invalid || rhs.state == ConstState::invalid)
                    updates.push_back({i, state(ConstState::invalid)});
                else if (lhs.state == ConstState::unsupported || rhs.state == ConstState::unsupported)
                    updates.push_back({i, state(ConstState::unsupported)});
                else if (lhs.state == ConstState::overflow || rhs.state == ConstState::overflow)
                    updates.push_back({i, state(ConstState::overflow)});
                else if (lhs.value && rhs.value) {
                    input.lhs = *lhs.value;
                    input.rhs = *rhs.value;
                    pending.push_back({i, input});
                }
            }
        }
        bool changed = false;
        for (const auto& update : updates) {
            if (update.second.state == ConstState::unknown) continue;
            publish(update.first, update.second);
            changed = true;
        }
        if (!pending.empty()) {
            stage_used = true;
            if (!run_batch(pending, true)) return out;
            changed = true;
        }
        if (!changed) { out.converged = true; break; }
        ++out.rounds;
    }
    if (!out.converged) {
        // A final read-only readiness check distinguishes an exhausted bound
        // from a fixed point reached on the last permitted round.
        bool ready = false;
        for (std::size_t i = 0; i < body.instructions.size() && !ready; ++i) {
            const auto& inst = body.instructions[i];
            if (!valid_result(i) || out.instructions[i].fact.state != ConstState::unknown) continue;
            const unsigned width = integer_width(inst.type);
            if (!width || inst.flags || integer_width(body.temps[inst.result].type) != width) continue;
            if (inst.op == lowir::Opcode::Const || inst.op == lowir::Opcode::Copy)
                ready = operand(body, inst.ops[0], width, out.temps).state != ConstState::unknown;
            else if (inst.op == lowir::Opcode::Phi)
                ready = phi_fact(body, inst, width, out.temps).state != ConstState::unknown;
            else if (integer_neg(inst)) {
                const auto a = operand(body, inst.ops[0], width, out.temps, true);
                ready = a.state != ConstState::unknown && (a.state != ConstState::known || a.value.has_value());
            }
            else if (inst.op == lowir::Opcode::Binary) {
                FoldInput input;
                const auto a = operand(body, inst.ops[0], width, out.temps);
                const auto b = operand(body, inst.ops[1], width, out.temps);
                ready = !binary_input(inst, width, 0, 0, input) ||
                    (a.value && b.value) || a.state == ConstState::invalid ||
                    b.state == ConstState::invalid || a.state == ConstState::unsupported ||
                    b.state == ConstState::unsupported || a.state == ConstState::overflow ||
                    b.state == ConstState::overflow;
            }
        }
        out.limit_reached = ready;
        out.converged = !ready;
    }
    // Ask the real stage even for an empty workload, so an explicit GPU
    // request cannot silently succeed when the backend is unavailable.
    if (!stage_used && !run_batch({}, false)) return out;
    return out;
}

} } // namespace cxc::gpu_compile
