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
    const auto facts=plan_lowir_fold_facts(body);
    assert(facts.plan.items.size()==3&&facts.skipped.size()==3);
    assert(facts.plan.items[0].instruction==1&&facts.plan.items[1].instruction==4&&facts.plan.items[2].instruction==5);
    assert(facts.skipped[0]==0&&facts.skipped[1]==2&&facts.skipped[2]==3);
    body.instructions.clear();
    body.instructions.push_back(flagged);
    assert(plan_unflagged_lowir_folds(body).items.empty());
    const auto all_flagged=plan_lowir_fold_facts(body);
    assert(all_flagged.plan.items.empty()&&all_flagged.skipped.size()==1&&all_flagged.skipped[0]==0);
    body.instructions.clear();
    assert(plan_unflagged_lowir_folds(body).items.empty());
    const auto no_instructions=plan_lowir_fold_facts(body);
    assert(no_instructions.plan.items.empty()&&no_instructions.skipped.empty());

    // Actual ordinals cross 64 and 128: exact increasing candidate and
    // skipped IDs, unsupported/flagged binaries accounted once, nonbinary
    // instructions never added. No synthetic membership set.
    lowir::Instruction nonbinary=add;nonbinary.op=lowir::Opcode::Copy;
    for(std::size_t i=0;i<33;++i) {
        body.instructions.push_back(add);
        body.instructions.push_back(flagged);
        body.instructions.push_back(wide_literal);
        body.instructions.push_back(nonbinary);
    }
    const auto large=plan_lowir_fold_facts(body);
    assert(large.plan.items.size()==33&&large.skipped.size()==66);
    for(std::size_t i=0;i<33;++i) {
        assert(large.plan.items[i].instruction==4*i);
        assert(large.skipped[2*i]==4*i+1&&large.skipped[2*i+1]==4*i+2);
        assert(body.instructions[4*i+3].op==lowir::Opcode::Copy);
    }
    const auto large_values=fold_lowir(large.plan,Device::cpu);
    assert(large_values&&large_values.values.size()==33);
    for(std::size_t i=0;i<33;++i)
        assert(large_values.values[i].instruction==4*i&&large_values.values[i].value&&*large_values.values[i].value==12);
}

} } // namespace cxc::gpu_compile
