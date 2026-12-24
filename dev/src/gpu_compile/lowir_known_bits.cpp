#include "lowir_known_bits.hpp"

namespace cxc { namespace gpu_compile {
namespace {

unsigned integer_width(lowir::Type type)
{
    using K = lowir::TypeKind;
    switch (type.kind()) {
    case K::I1: return 1;
    case K::I8: case K::U8: return 8;
    case K::I16: case K::U16: return 16;
    case K::I32: case K::U32: return 32;
    case K::I64: return 64;
    default: return 0;
    }
}

std::uint64_t width_mask(unsigned width)
{
    return width == 64 ? ~std::uint64_t{0} : (std::uint64_t{1} << width) - 1;
}

LowirKnownBits read_operand(const lowir::FunctionBody& body, lowir::Value value,
                           unsigned width, const std::vector<LowirKnownBits>& temps)
{
    LowirKnownBits unknown{width, 0, 0};
    if (!width) return unknown;
    if (value.kind == lowir::ValueKind::Integer && value.index < body.literals.size()) {
        const auto& literal = body.literals[value.index];
        if (literal.high) return unknown;
        const auto mask = width_mask(width);
        const auto one = literal.low & mask;
        return {width, mask ^ one, one};
    }
    if (value.kind == lowir::ValueKind::Temp && value.index < temps.size() &&
        temps[value.index].width == width) return temps[value.index];
    return unknown;
}

LowirKnownBits binary_bits(lowir::BinaryOp op, LowirKnownBits a, LowirKnownBits b)
{
    const unsigned width = a.width;
    const auto mask = width_mask(width);
    LowirKnownBits out{width, 0, 0};
    using B = lowir::BinaryOp;
    switch (op) {
    case B::And:
        out.known_zero = a.known_zero | b.known_zero;
        out.known_one = a.known_one & b.known_one;
        break;
    case B::Or:
        out.known_zero = a.known_zero & b.known_zero;
        out.known_one = a.known_one | b.known_one;
        break;
    case B::Xor:
        out.known_zero = (a.known_zero & b.known_zero) | (a.known_one & b.known_one);
        out.known_one = (a.known_zero & b.known_one) | (a.known_one & b.known_zero);
        break;
    case B::Shl: case B::Shr: case B::UShr: {
        if ((b.known_zero | b.known_one) != mask || b.known_one >= width) break;
        const unsigned shift = static_cast<unsigned>(b.known_one);
        if (!shift) return a;
        if (op == B::Shl) {
            out.known_zero = (a.known_zero << shift) | ((std::uint64_t{1} << shift) - 1);
            out.known_one = a.known_one << shift;
        } else {
            const auto fill = mask ^ (mask >> shift);
            const auto sign = std::uint64_t{1} << (width - 1);
            out.known_zero = a.known_zero >> shift;
            out.known_one = a.known_one >> shift;
            if (op == B::UShr || (a.known_zero & sign)) out.known_zero |= fill;
            else if (a.known_one & sign) out.known_one |= fill;
        }
        break;
    }
    default: break;
    }
    out.known_zero &= mask;
    out.known_one &= mask;
    return out;
}

LowirKnownBits evaluate(const lowir::FunctionBody& body, const lowir::Instruction& inst,
                        unsigned width, const std::vector<LowirKnownBits>& temps)
{
    LowirKnownBits unknown{width, 0, 0};
    if (!width || inst.flags || integer_width(inst.type) != width) return unknown;
    auto read = [&](lowir::Value value) { return read_operand(body, value, width, temps); };
    using O = lowir::Opcode;
    switch (inst.op) {
    case O::Const: case O::Copy: return read(inst.ops[0]);
    case O::Binary:
        return binary_bits(static_cast<lowir::BinaryOp>(inst.sub), read(inst.ops[0]), read(inst.ops[1]));
    case O::Phi: {
        const std::size_t first = inst.extra_first, count = inst.extra_count;
        if (!count || count % 2 || first > body.operands.size() ||
            count > body.operands.size() - first) return unknown;
        LowirKnownBits common{width, width_mask(width), width_mask(width)};
        for (std::size_t i = 0; i < count; i += 2) {
            auto value = body.operands[first + i];
            auto block = body.operands[first + i + 1];
            if (value.kind == lowir::ValueKind::Block) {
                const auto tmp = value; value = block; block = tmp;
            }
            if (block.kind != lowir::ValueKind::Block || block.index >= body.blocks.size())
                return unknown;
            const auto incoming = read(value);
            common.known_zero &= incoming.known_zero;
            common.known_one &= incoming.known_one;
        }
        return common;
    }
    default: return unknown;
    }
}

} // namespace

LowirKnownBitsResult lowir_known_bits(const lowir::FunctionBody& body, std::size_t max_rounds)
{
    LowirKnownBitsResult result;
    result.temps.resize(body.temps.size());
    for (std::size_t i = 0; i < body.temps.size(); ++i) {
        auto& fact = result.temps[i];
        fact.width = integer_width(body.temps[i].type);
        const auto def = body.temps[i].def;
        if (fact.width && def < body.instructions.size() && body.instructions[def].result == i) {
            // Start definitions at the optimistic lattice element. Parameters
            // and missing definitions remain unknown throughout propagation.
            fact.known_zero = fact.known_one = width_mask(fact.width);
        }
    }
    for (std::size_t round = 0; round < max_rounds; ++round) {
        bool changed = false;
        ++result.rounds;
        for (std::size_t i = 0; i < body.instructions.size(); ++i) {
            const auto& inst = body.instructions[i];
            if (inst.result >= result.temps.size() || body.temps[inst.result].def != i) continue;
            auto& current = result.temps[inst.result];
            const auto next = evaluate(body, inst, current.width, result.temps);
            if (current.known_zero != next.known_zero || current.known_one != next.known_one) {
                current = next;
                changed = true;
            }
        }
        if (!changed) {
            result.converged = true;
            // A bit present in both masks has no consistent value. This can
            // remain in a cycle with no independently established input.
            for (auto& fact : result.temps) {
                const auto overlap = fact.known_zero & fact.known_one;
                fact.known_zero &= ~overlap;
                fact.known_one &= ~overlap;
            }
            return result;
        }
    }
    result.limit_reached = true;
    for (auto& fact : result.temps) fact.known_zero = fact.known_one = 0;
    return result;
}

} } // namespace cxc::gpu_compile
