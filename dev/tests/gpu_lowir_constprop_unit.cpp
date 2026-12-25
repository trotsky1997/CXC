#include "gpu_compile/lowir_constprop.hpp"
#include "lowir/builder.h"

#include <cstdlib>
#include <cstdio>
#include <cstdint>

using namespace cxc::gpu_compile;

namespace {
#define require(...) do { \
    if (!static_cast<bool>((__VA_ARGS__))) { \
        std::fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #__VA_ARGS__); \
        std::abort(); \
    } \
} while(false)

struct Body {
    lowir::FunctionBody body;
    const lowir::Type type;
    explicit Body(lowir::TypeKind kind = lowir::TypeKind::I32) : type(lowir::Type::scalar(kind)) {}

    lowir::Value integer(std::uint64_t bits, std::uint64_t high = 0)
    {
        const auto id = static_cast<std::uint32_t>(body.literals.size());
        body.literals.push_back({bits, high});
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

    lowir::TempId unary(lowir::UnaryOp op, lowir::Value a)
    {
        return emit(lowir::Opcode::Unary, a, lowir::Value::none(), static_cast<std::uint8_t>(op));
    }

    lowir::TempId phi(lowir::Value a, lowir::Value b)
    {
        // This analysis-only body still needs real predecessor identities:
        // the constprop reader validates each block index in phi operands.
        if (body.blocks.empty()) {
            for (unsigned i = 0; i < 2; ++i) {
                lowir::Block block{};
                block.first = block.last = lowir::kNoId;
                block.kind = lowir::BlockKind::Plain;
                body.blocks.push_back(block);
            }
        }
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
        // Plain LowIR neg is modular, including the unsigned bit pattern
        // of the sign bit. These are analysis-only IR, not C++ signed
        // minimum negation execution.
        using TK = lowir::TypeKind;
        for (const auto kind : {TK::I8, TK::U8, TK::I16, TK::U16, TK::I32, TK::U32, TK::I64}) {
            const unsigned width = (kind == TK::I8 || kind == TK::U8) ? 8 :
                (kind == TK::I16 || kind == TK::U16) ? 16 :
                (kind == TK::I64 ? 64 : 32);
            const auto mask = width == 64 ? ~std::uint64_t(0) : (std::uint64_t(1)<<width)-1;
            const auto signbit = std::uint64_t(1) << (width-1);
            Body b(kind);
            const auto zero = b.unary(lowir::UnaryOp::Neg, b.integer(0));
            const auto minus_one = b.unary(lowir::UnaryOp::Neg, b.integer(1));
            const auto minimum = b.unary(lowir::UnaryOp::Neg, b.integer(signbit));
            const auto reverse = b.unary(lowir::UnaryOp::Neg, lowir::Value::temp(minus_one));
            const auto carrier = b.unary(lowir::UnaryOp::Neg, b.integer(~std::uint64_t(0), ~std::uint64_t(0)));
            const auto invalid = b.unary(lowir::UnaryOp::Neg,
                lowir::Value::make(lowir::ValueKind::Integer, 999));
            const auto noncanonical = b.unary(lowir::UnaryOp::Neg, b.integer(1, 2));
            const auto flagged = b.unary(lowir::UnaryOp::Neg, b.integer(1));
            b.body.instructions[b.body.temps[flagged].def].flags = lowir::IF_NO_WRAP;
            const auto other = b.unary(lowir::UnaryOp::BitNot, b.integer(1));
            const auto result = constprop_lowir(b.body, Device::cpu);
            require(static_cast<bool>(result) && result.converged && !result.limit_reached);
            expect(result, zero, 0);
            expect(result, minus_one, mask);
            expect(result, minimum, signbit);
            expect(result, reverse, 1);
            expect(result, carrier, 1);
            require(result.temps[invalid].state == ConstState::invalid && !result.temps[invalid].value);
            for (const auto id : {noncanonical, flagged, other})
                require(result.temps[id].state == ConstState::unsupported && !result.temps[id].value);
            const auto bounded = constprop_lowir(b.body, Device::cpu, 0);
            require(static_cast<bool>(bounded) && bounded.limit_reached && !bounded.converged);
            require(!bounded.temps[minus_one].value);
        }
        Body unknown;
        lowir::Temp parameter{};
        parameter.def = lowir::kNoId;
        parameter.type = unknown.type;
        unknown.body.temps.push_back(parameter);
        unknown.body.parameter_count = 1;
        const auto neg = unknown.unary(lowir::UnaryOp::Neg, lowir::Value::temp(0));
        const auto u = constprop_lowir(unknown.body, Device::cpu);
        require(static_cast<bool>(u) && u.converged && u.temps[neg].state == ConstState::unknown && !u.temps[neg].value);
        Body floating(lowir::TypeKind::F64);
        const auto f = floating.unary(lowir::UnaryOp::Neg, floating.integer(1));
        const auto r = constprop_lowir(floating.body, Device::cpu);
        require(static_cast<bool>(r) && r.converged && r.temps[f].state == ConstState::unsupported && !r.temps[f].value);
    }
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
        const auto malformed_phi = b.phi(b.integer(4), b.integer(4));
        const auto phi_first = b.body.instructions[b.body.temps[malformed_phi].def].extra_first;
        b.body.operands[phi_first + 3] = lowir::Value::make(lowir::ValueKind::Block, 999);
        const auto r = constprop_lowir(b.body, Device::cpu);
        require(static_cast<bool>(r) && r.converged);
        require(r.temps[div].state == ConstState::invalid);
        require(r.temps[shift].state == ConstState::invalid);
        require(r.temps[malformed].state == ConstState::invalid);
        require(r.temps[flagged].state == ConstState::unsupported);
        require(r.temps[malformed_phi].state == ConstState::invalid && !r.temps[malformed_phi].value);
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
