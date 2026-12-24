#include "gpu_compile/lowir_constprop.hpp"

#include <cstdlib>
#include <cstdint>

using namespace cxc::gpu_compile;

namespace {
void require(bool condition) { if (!condition) std::abort(); }

struct Body {
    lowir::FunctionBody body;
    const lowir::Type type = lowir::Type::scalar(lowir::TypeKind::I32);

    lowir::Value integer(std::uint64_t bits)
    {
        const auto id = static_cast<std::uint32_t>(body.literals.size());
        body.literals.push_back({bits, 0});
        return lowir::Value::make(lowir::ValueKind::Integer, id);
    }

    lowir::TempId emit(lowir::Opcode op, lowir::Value a, lowir::Value b,
                       std::uint8_t sub = 0)
    {
        const auto id = static_cast<lowir::InstId>(body.instructions.size());
        const auto temp = static_cast<lowir::TempId>(body.temps.size());
        auto inst = lowir::make_instruction(op, type);
        inst.result = temp;
        inst.sub = sub;
        inst.ops[0] = a;
        inst.ops[1] = b;
        body.instructions.push_back(inst);
        lowir::Temp t{};
        t.type = type;
        t.def = id;
        body.temps.push_back(t);
        return temp;
    }

    lowir::TempId binary(lowir::BinaryOp op, lowir::Value a, lowir::Value b)
    {
        return emit(lowir::Opcode::Binary, a, b, static_cast<std::uint8_t>(op));
    }

    lowir::TempId phi(lowir::Value a, lowir::Value b)
    {
        const auto first = static_cast<std::uint32_t>(body.operands.size());
        body.operands.push_back(a);
        body.operands.push_back(lowir::Value::make(lowir::ValueKind::Block, 0));
        body.operands.push_back(b);
        body.operands.push_back(lowir::Value::make(lowir::ValueKind::Block, 1));
        const auto temp = emit(lowir::Opcode::Phi, lowir::Value::none(), lowir::Value::none());
        auto& inst = body.instructions.back();
        inst.extra_first = first;
        inst.extra_count = 4;
        return temp;
    }
};

void expect(const ConstPropResult& r, lowir::TempId id, std::uint64_t bits)
{
    require(id < r.temps.size());
    require(r.temps[id].state == ConstState::known);
    require(r.temps[id].value && *r.temps[id].value == bits);
}
}

int main()
{
    {
        Body b;
        const auto c = b.emit(lowir::Opcode::Const, b.integer(0xffffffffu), lowir::Value::none());
        const auto copy = b.emit(lowir::Opcode::Copy, lowir::Value::temp(c), lowir::Value::none());
        const auto sum = b.binary(lowir::BinaryOp::Add, lowir::Value::temp(copy), b.integer(3));
        const auto mul = b.binary(lowir::BinaryOp::Mul, lowir::Value::temp(sum), b.integer(21));
        const auto independent = b.binary(lowir::BinaryOp::Sub, b.integer(0), b.integer(1));
        const auto same = b.phi(lowir::Value::temp(mul), b.integer(42));
        const auto different = b.phi(lowir::Value::temp(mul), lowir::Value::temp(independent));
        const auto before = b.body.instructions.size();
        const auto r = constprop_lowir(b.body, Device::cpu);
        require(static_cast<bool>(r) && r.converged && !r.limit_reached);
        require(r.used == Device::cpu && !r.fallback && r.fold_batches >= 2);
        expect(r, c, 0xffffffffu);
        expect(r, copy, 0xffffffffu);
        expect(r, sum, 2);
        expect(r, mul, 42);
        expect(r, independent, 0xffffffffu);
        expect(r, same, 42);
        require(r.temps[different].state == ConstState::unknown && !r.temps[different].value);
        require(b.body.instructions.size() == before);
        require(b.body.instructions[sum].ops[0].index == copy);
        const auto limited = constprop_lowir(b.body, Device::cpu, 1);
        require(static_cast<bool>(limited) && limited.limit_reached && !limited.converged);
        require(limited.rounds == 1);
    }
    {
        Body b;
        const auto div = b.binary(lowir::BinaryOp::Div, b.integer(1), b.integer(0));
        const auto shift = b.binary(lowir::BinaryOp::Shl, b.integer(1), b.integer(32));
        const auto malformed = b.emit(lowir::Opcode::Copy,
            lowir::Value::make(lowir::ValueKind::Integer, 999), lowir::Value::none());
        const auto flagged = b.binary(lowir::BinaryOp::Add, b.integer(1), b.integer(2));
        b.body.instructions[flagged].flags = 1;
        const auto r = constprop_lowir(b.body, Device::cpu);
        require(static_cast<bool>(r) && r.converged);
        require(r.temps[div].state == ConstState::invalid);
        require(r.temps[shift].state == ConstState::invalid);
        require(r.temps[malformed].state == ConstState::invalid);
        require(r.temps[flagged].state == ConstState::unsupported);
        const auto automatic = constprop_lowir(b.body, Device::automatic);
        require(static_cast<bool>(automatic));
        require(automatic.fallback == (automatic.used == Device::cpu));
    }
    {
        Body b;
        const auto phi = b.phi(b.integer(1), b.integer(1));
        const auto r = constprop_lowir(b.body, Device::cpu, 0);
        require(r.limit_reached && r.rounds == 0 && !r.temps[phi].value);
        const auto gpu = constprop_lowir(b.body, Device::gpu);
#if !defined(CXC_GPU_CUDA)
        require(!static_cast<bool>(gpu));
#else
        (void)gpu;
#endif
    }
}
