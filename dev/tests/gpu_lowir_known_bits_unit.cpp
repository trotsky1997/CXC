#include "../src/gpu_compile/lowir_known_bits.hpp"

#include <cassert>
#include <cstdint>

namespace {
namespace ir = cxc::lowir;
using cxc::gpu_compile::lowir_known_bits;

ir::Value value(ir::ValueKind kind, std::uint32_t index)
{
    ir::Value v{};
    v.kind = kind;
    v.index = index;
    return v;
}

struct Fixture {
    ir::FunctionBody body;
    ir::Type type;

    explicit Fixture(ir::Type t) : type(t) {}

    ir::Value literal(std::uint64_t n)
    {
        ir::Literal lit{};
        lit.low = n;
        lit.high = 0;
        body.literals.push_back(lit);
        return value(ir::ValueKind::Integer, static_cast<std::uint32_t>(body.literals.size() - 1));
    }

    ir::Value instruction(ir::Opcode op, ir::Value a, ir::Value b = {})
    {
        const auto id = static_cast<ir::TempId>(body.temps.size());
        const auto def = static_cast<ir::InstId>(body.instructions.size());
        ir::Temp temp{};
        temp.type = type;
        temp.def = def;
        body.temps.push_back(temp);
        ir::Instruction inst{};
        inst.op = op;
        inst.type = type;
        inst.result = id;
        inst.ops[0] = a;
        inst.ops[1] = b;
        body.instructions.push_back(inst);
        return value(ir::ValueKind::Temp, id);
    }

    ir::Value binary(ir::BinaryOp op, ir::Value a, ir::Value b)
    {
        const auto result = instruction(ir::Opcode::Binary, a, b);
        body.instructions.back().sub = static_cast<decltype(body.instructions.back().sub)>(op);
        return result;
    }
};

void bitwise_and_shifts()
{
    Fixture f{ir::Type{ir::TypeKind::U8}};
    const auto a = f.instruction(ir::Opcode::Copy, f.literal(0xA5));
    const auto b = f.binary(ir::BinaryOp::And, a, f.literal(0x0F));
    const auto c = f.binary(ir::BinaryOp::Or, b, f.literal(0x80));
    const auto d = f.binary(ir::BinaryOp::Xor, c, f.literal(0xFF));
    const auto e = f.binary(ir::BinaryOp::Shl, d, f.literal(2));
    const auto g = f.binary(ir::BinaryOp::UShr, a, f.literal(4));
    const auto h = f.binary(ir::BinaryOp::Shr, a, f.literal(4));
    const auto bad = f.binary(ir::BinaryOp::Shl, a, f.literal(8));
    const auto negative = f.binary(ir::BinaryOp::UShr, a, f.literal(~std::uint64_t{0}));
    const auto result = lowir_known_bits(f.body);
    assert(result.converged && !result.limit_reached);
    auto check = [&](ir::Value v, std::uint64_t one) {
        const auto& bits = result.temps[v.index];
        assert(bits.width == 8 && bits.known_one == one && bits.known_zero == (0xFF ^ one));
    };
    check(b, 0x05); check(c, 0x85); check(d, 0x7A); check(e, 0xE8);
    check(g, 0x0A); check(h, 0xFA);
    assert(!result.temps[bad.index].known_zero && !result.temps[bad.index].known_one);
    assert(!result.temps[negative.index].known_zero && !result.temps[negative.index].known_one);
}

void phi_loop()
{
    Fixture f{ir::Type{ir::TypeKind::U32}};
    f.body.blocks.resize(2);
    const auto initial = f.literal(0);
    const auto phi = f.instruction(ir::Opcode::Phi, {});
    const auto next = f.binary(ir::BinaryOp::Or, phi, f.literal(1));
    auto& inst = f.body.instructions[0];
    inst.extra_first = 0;
    inst.extra_count = 4;
    f.body.operands = {value(ir::ValueKind::Block, 0), initial,
                       value(ir::ValueKind::Block, 1), next};
    const auto result = lowir_known_bits(f.body);
    assert(result.converged);
    const auto p = result.temps[phi.index];
    assert(p.known_zero == 0xFFFFFFFEULL && p.known_one == 0);
    const auto n = result.temps[next.index];
    assert(n.known_zero == 0xFFFFFFFEULL && n.known_one == 1);
    const auto bounded = lowir_known_bits(f.body, 1);
    assert(bounded.limit_reached && !bounded.converged);
    for (const auto& bits : bounded.temps) assert(!bits.known_zero && !bits.known_one);
}

void unknown_inputs()
{
    Fixture f{ir::Type{ir::TypeKind::U8}};
    ir::Temp parameter{};
    parameter.type = f.type;
    parameter.def = ir::kNoId;
    f.body.temps.push_back(parameter);
    const auto input = value(ir::ValueKind::Temp, 0);
    const auto masked = f.binary(ir::BinaryOp::And, input, f.literal(0x0F));
    const auto shifted = f.binary(ir::BinaryOp::Shl, masked, input);
    const auto result = lowir_known_bits(f.body);
    assert(result.converged);
    assert(result.temps[masked.index].known_zero == 0xF0);
    assert(result.temps[masked.index].known_one == 0);
    assert(!result.temps[shifted.index].known_zero && !result.temps[shifted.index].known_one);
}

} // namespace

int main()
{
    bitwise_and_shifts();
    phi_loop();
    unknown_inputs();
}
