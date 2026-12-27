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

    // Existing unfiltered planner remains the exact input for other callers.
    // The facts role excludes every nonzero flag, preserves order and keeps
    // unsupported original operations omitted by the first real planner.
    body.instructions.clear();
    lowir::Instruction flagged=add;flagged.flags=1;
    body.instructions.push_back(flagged);
    body.instructions.push_back(add);
    body.instructions.push_back(wide_literal);
    flagged.flags=2;body.instructions.push_back(flagged);
    body.instructions.push_back(divide);
    body.instructions.push_back(add);
    const auto original=plan_lowir_folds(body);
    assert(original.items.size()==5&&original.items[0].instruction==0&&original.items[2].instruction==3);
    const auto unflagged=plan_unflagged_lowir_folds(body);
    assert(unflagged.items.size()==3&&unflagged.items[0].instruction==1&&
           unflagged.items[1].instruction==4&&unflagged.items[2].instruction==5);
    assert(unflagged.items[0].input.op==FoldOp::add&&unflagged.items[0].input.lhs==7&&unflagged.items[0].input.rhs==5);
    assert(unflagged.items[1].input.op==FoldOp::div);
    const auto unflagged_result=fold_lowir(unflagged,Device::cpu);
    assert(unflagged_result&&unflagged_result.values.size()==3);
    assert(unflagged_result.values[0].instruction==1&&unflagged_result.values[0].value&&*unflagged_result.values[0].value==12);
    assert(unflagged_result.values[1].instruction==4&&unflagged_result.values[1].value&&*unflagged_result.values[1].value==1);
    assert(unflagged_result.values[2].instruction==5&&unflagged_result.values[2].value&&*unflagged_result.values[2].value==12);
    assert(body.instructions[0].flags==1&&body.instructions[3].flags==2&&body.instructions[2].ops[1].index==2);
    body.instructions.clear();
    body.instructions.push_back(flagged);
    assert(plan_unflagged_lowir_folds(body).items.empty());
    body.instructions.clear();
    assert(plan_unflagged_lowir_folds(body).items.empty());
}

} } // namespace cxc::gpu_compile
