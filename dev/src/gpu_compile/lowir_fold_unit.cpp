#include "lowir_fold.hpp"

#include <cassert>

namespace cxc { namespace gpu_compile {

// Small self-contained unit entry point for the repository's test runner.
// It uses actual LowIR instruction records and checks that unsupported
// literal shapes are omitted while independent integer arithmetic is planned.
void lowir_fold_unit()
{
    lowir::FunctionBody body;
    body.literals = {{7, 0}, {5, 0}, {1, 1}};
    lowir::Instruction add{};
    add.op = lowir::Opcode::Binary;
    add.sub = static_cast<std::uint8_t>(lowir::BinaryOp::Add);
    add.type = lowir::Type::scalar(lowir::TypeKind::I32);
    add.ops[0] = lowir::Value::make(lowir::ValueKind::Integer, 0);
    add.ops[1] = lowir::Value::make(lowir::ValueKind::Integer, 1);
    body.instructions.push_back(add);

    lowir::Instruction wide_literal = add;
    wide_literal.sub = static_cast<std::uint8_t>(lowir::BinaryOp::Mul);
    wide_literal.ops[1] = lowir::Value::make(lowir::ValueKind::Integer, 2);
    body.instructions.push_back(wide_literal);

    lowir::Instruction divide = add;
    divide.sub = static_cast<std::uint8_t>(lowir::BinaryOp::Div);
    divide.ops[0] = lowir::Value::make(lowir::ValueKind::Integer, 0);
    divide.ops[1] = lowir::Value::make(lowir::ValueKind::Integer, 1);
    body.instructions.push_back(divide);

    const auto plan = plan_lowir_folds(body);
    assert(plan.items.size() == 2);
    assert(plan.items[0].instruction == 0);
    assert(plan.items[1].instruction == 2);
    const auto result = fold_lowir(plan, Device::cpu);
    assert(result && result.used == Device::cpu);
    assert(result.values.size() == 2);
    assert(result.values[0].value && *result.values[0].value == 12);
    assert(result.values[1].value && *result.values[1].value == 1);
}

} } // namespace cxc::gpu_compile
