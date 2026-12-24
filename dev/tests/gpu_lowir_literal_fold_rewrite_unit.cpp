#include "gpu_compile/lowir_literal_fold_rewrite.hpp"
#include "lowir/builder.h"

#include <cstdlib>
#include <cstring>
#include <limits>
#include <vector>

using namespace cxc::gpu_compile;

namespace {
template<class T> void require(const T& condition)
{
    if (!static_cast<bool>(condition)) std::abort();
}

lowir::NameId name(lowir::Program& p, const char* text)
{
    return p.names.intern(text, static_cast<std::uint32_t>(std::strlen(text)));
}

lowir::SymbolId function(lowir::Program& p)
{
    lowir::Signature signature{};
    signature.first_parameter = static_cast<std::uint32_t>(p.parameters.size());
    signature.result = lowir::Type::scalar(lowir::TypeKind::I32);
    const auto id = p.symbol_for(name(p, "literal_rewrite"));
    p.declare_function(id, lowir::SymbolKind::FunctionDefinition, p.add_signature(signature));
    return id;
}

lowir::FunctionBody& body_for(lowir::Program& p, lowir::SymbolId id)
{
    return *p.functions[p.symbols[id].detail].body;
}

void require_constant(const lowir::FunctionBody& body, lowir::InstId id, std::int64_t value)
{
    const auto& inst = body.instructions[id];
    require(inst.op == lowir::Opcode::Const);
    require(inst.ops[0].kind == lowir::ValueKind::Integer);
    require(inst.ops[0].index < body.literals.size());
    const auto expected = lowir::integer_literal(value);
    const auto actual = body.literals[inst.ops[0].index];
    require(actual.low == expected.low && actual.high == expected.high);
}

void test_rewrite_graph()
{
    lowir::Program p;
    const auto id = function(p);
    lowir::FunctionBuilder b(p, id);
    const auto entry = b.add_block(name(p, "entry"));
    b.place_block(entry);
    b.set_insertion_block(entry);
    const auto i32 = lowir::Type::scalar(lowir::TypeKind::I32);
    b.set_current_location(lowir::DebugLocation{name(p, "fold.cpp"), 12, 4, 0});
    const auto sum = b.binary(lowir::BinaryOp::Add, i32, b.integer(17), b.integer(25), name(p, "sum"));
    const auto divzero = b.binary(lowir::BinaryOp::Div, i32, b.integer(9), b.integer(0), name(p, "divzero"));
    const auto difference = b.binary(lowir::BinaryOp::Sub, i32, b.integer(2), b.integer(9), name(p, "difference"));
    const auto dependent = b.binary(lowir::BinaryOp::Add, i32, lowir::Value::temp(sum), b.integer(1), name(p, "dependent"));
    b.ret(i32, lowir::Value::temp(dependent));
    b.finish();
    auto& body = body_for(p, id);
    const auto sum_id = body.temps[sum].def;
    const auto zero_id = body.temps[divzero].def;
    const auto diff_id = body.temps[difference].def;
    const auto dependent_id = body.temps[dependent].def;
    const auto original_sum = body.instructions[sum_id];
    const auto original_count = body.instructions.size();
    const auto result = rewrite_lowir_literal_folds(body, Device::cpu);
    require(result && result.used == Device::cpu && !result.fallback);
    require(result.rewritten == 2 && result.skipped == 1);
    require(body.instructions.size() == original_count);
    require_constant(body, sum_id, 42);
    require_constant(body, diff_id, -7);
    require(body.instructions[sum_id].type == original_sum.type);
    require(body.instructions[sum_id].location == original_sum.location);
    require(body.instructions[sum_id].next == original_sum.next);
    require(body.temps[sum].def == sum_id && body.temps[sum].type == i32);
    require(body.instructions[zero_id].op == lowir::Opcode::Binary);
    require(body.instructions[dependent_id].op == lowir::Opcode::Binary);
    const auto again = rewrite_lowir_literal_folds(body, Device::cpu);
    require(again && again.rewritten == 0 && again.skipped == 1);
}

void test_undefined_and_flagged()
{
    lowir::Program p;
    const auto id = function(p);
    lowir::FunctionBuilder b(p, id);
    const auto entry = b.add_block(name(p, "entry"));
    b.place_block(entry);
    b.set_insertion_block(entry);
    const auto i32 = lowir::Type::scalar(lowir::TypeKind::I32);
    const auto overflow = b.binary(lowir::BinaryOp::Add, i32, b.integer(2147483647), b.integer(1), name(p, "overflow"));
    const auto shift = b.binary(lowir::BinaryOp::Shl, i32, b.integer(1), b.integer(32), name(p, "shift"));
    const auto flagged = b.binary(lowir::BinaryOp::Mul, i32, b.integer(6), b.integer(7), name(p, "flagged"));
    b.ret(i32, lowir::Value::temp(flagged));
    b.finish();
    auto& body = body_for(p, id);
    const auto overflow_id = body.temps[overflow].def;
    const auto shift_id = body.temps[shift].def;
    const auto flagged_id = body.temps[flagged].def;
    body.instructions[flagged_id].flags = 1;
    const auto result = rewrite_lowir_literal_folds(body, Device::cpu);
    require(result && result.rewritten == 0);
    require(body.instructions[overflow_id].op == lowir::Opcode::Binary);
    require(body.instructions[shift_id].op == lowir::Opcode::Binary);
    require(body.instructions[flagged_id].op == lowir::Opcode::Binary);
    require(body.instructions[flagged_id].flags == 1);
}

void test_device_selection()
{
    lowir::Program p;
    const auto id = function(p);
    lowir::FunctionBuilder b(p, id);
    const auto entry = b.add_block(name(p, "entry"));
    b.place_block(entry);
    b.set_insertion_block(entry);
    const auto i32 = lowir::Type::scalar(lowir::TypeKind::I32);
    const auto sum = b.binary(lowir::BinaryOp::Add, i32, b.integer(20), b.integer(22), name(p, "sum"));
    b.ret(i32, lowir::Value::temp(sum));
    b.finish();
    auto& body = body_for(p, id);
    const auto inst = body.temps[sum].def;
#if !defined(CXC_GPU_CUDA)
    const auto gpu = rewrite_lowir_literal_folds(body, Device::gpu);
    require(!gpu && gpu.rewritten == 0);
    require(body.instructions[inst].op == lowir::Opcode::Binary);
#endif
    const auto automatic = rewrite_lowir_literal_folds(body, Device::automatic);
    require(automatic && automatic.rewritten == 1);
#if !defined(CXC_GPU_CUDA)
    require(automatic.used == Device::cpu && automatic.fallback);
#endif
    require_constant(body, inst, 42);
}
} // namespace

int main()
{
    test_rewrite_graph();
    test_undefined_and_flagged();
    test_device_selection();
}
