#include "gpu_compile/lowir_integer_faults.hpp"
#include "gpu_compile/lowir_facts.hpp"
#include "lowir/builder.h"
#include <sstream>
#include <cstring>

#include <cassert>
#include <cstdint>

using namespace cxc::gpu_compile;

namespace {

// Construct the same dense records used by LowIR producers. Each appended
// instruction is linked into the active block unless explicitly detached.
struct Fixture {
    lowir::Program program;
    lowir::FunctionBody body;
    ConstPropResult constants;

    Fixture() {
        lowir::Block block{};
        block.first = block.last = lowir::kNoId;
        body.blocks.push_back(block);
        body.layout.push_back(0);
    }

    lowir::Value literal(std::uint64_t low, std::uint64_t high = 0) {
        lowir::Literal bits{};
        bits.low = low;
        bits.high = high;
        const auto id = static_cast<std::uint32_t>(body.literals.size());
        body.literals.push_back(bits);
        lowir::Value v{};
        v.kind = lowir::ValueKind::Integer;
        v.index = id;
        return v;
    }

    lowir::Value temp(lowir::Type type, ConstFact fact) {
        const auto id = static_cast<std::uint32_t>(body.temps.size());
        lowir::Temp t{};
        t.type = type;
        t.def = lowir::kNoId;
        body.temps.push_back(t);
        constants.temps.push_back(fact);
        lowir::Value v{};
        v.kind = lowir::ValueKind::Temp;
        v.index = id;
        return v;
    }

    lowir::InstId binary(lowir::Type type, lowir::BinaryOp op,
                         lowir::Value lhs, lowir::Value rhs, bool active = true) {
        auto inst=lowir::make_instruction(lowir::Opcode::Binary,type);
        inst.sub = static_cast<std::uint8_t>(op);
        inst.ops[0] = lhs;
        inst.ops[1] = rhs;
        inst.next = lowir::kNoId;
        const auto id = static_cast<lowir::InstId>(body.instructions.size());
        body.instructions.push_back(inst);
        if (active) {
            auto& block = body.blocks[0];
            if (block.first == lowir::kNoId) block.first = id;
            else body.instructions[block.last].next = id;
            block.last = id;
        }
        return id;
    }

    auto observations() const {
        return lowir_integer_faults(program, body, constants);
    }
};

void literal_faults()
{
    Fixture f;
    using T = lowir::TypeKind;
    using B = lowir::BinaryOp;
    using F = IntegerFaultKind;
    const lowir::Type i8=lowir::Type::scalar(T::I8), u8=lowir::Type::scalar(T::U8), i32=lowir::Type::scalar(T::I32), u32=lowir::Type::scalar(T::U32), i64=lowir::Type::scalar(T::I64);
    const auto zero = f.literal(0);
    const auto one = f.literal(1);
    const auto a = f.binary(i8, B::Div, f.literal(128), f.literal(255));
    const auto b = f.binary(i32, B::Mod, f.literal(0x80000000), f.literal(UINT64_MAX, UINT64_MAX));
    const auto c = f.binary(u32, B::UDiv, one, zero);
    const auto d = f.binary(u8, B::UMod, one, zero);
    const auto e = f.binary(i64, B::Div, f.literal(std::uint64_t{1} << 63), f.literal(UINT64_MAX));
    const auto g = f.binary(i8, B::Shl, one, f.literal(8));
    const auto h = f.binary(i8, B::Shr, one, f.literal(UINT64_MAX, UINT64_MAX));
    const auto j = f.binary(u32, B::UShr, one, f.literal(32));
    f.binary(u8, B::UDiv, f.literal(128), f.literal(255));
    f.binary(u8, B::UMod, f.literal(128), f.literal(255));
    f.binary(i8, B::Div, f.literal(128), one);
    f.binary(i8, B::Shl, one, f.literal(7));
    f.binary(i64, B::Shr, one, f.literal(63));
    f.binary(i8, B::Add, one, zero);
    f.binary(i8, B::Div, one, zero, false);
    const auto rows = f.observations();
    assert(rows.size() == 8);
    const lowir::InstId ids[] = {a, b, c, d, e, g, h, j};
    const F kinds[] = {F::signed_divide_overflow, F::signed_divide_overflow,
        F::divide_by_zero, F::divide_by_zero, F::signed_divide_overflow,
        F::shift_count_outside_width, F::shift_count_outside_width, F::shift_count_outside_width};
    const unsigned widths[] = {8, 32, 32, 8, 64, 8, 8, 32};
    for (unsigned n = 0; n < 8; ++n) {
        assert(rows[n].instruction == ids[n] && rows[n].block == 0);
        assert(rows[n].kind == kinds[n] && rows[n].width == widths[n]);
        assert(rows[n].rhs.kind == IntegerEvidenceKind::literal);
    }
    assert(rows[6].rhs.bits == 255);
}

void constant_facts()
{
    Fixture f;
    using T = lowir::TypeKind;
    using B = lowir::BinaryOp;
    const lowir::Type i16=lowir::Type::scalar(T::I16), i32=lowir::Type::scalar(T::I32);
    const auto unknown = f.temp(i16, {ConstState::unknown, std::nullopt});
    const auto zero = f.temp(i16, {ConstState::known, 0});
    const auto minimum = f.temp(i16, {ConstState::known, 0x8000});
    const auto minus_one = f.temp(i16, {ConstState::known, 0xffff});
    const auto wrong_type = f.temp(i32, {ConstState::known, 0});
    const auto a = f.binary(i16, B::Div, unknown, zero);
    const auto b = f.binary(i16, B::Mod, minimum, minus_one);
    f.binary(i16, B::Div, unknown, minus_one);
    f.binary(i16, B::Div, minimum, wrong_type);
    f.binary(i16, B::Shl, minimum, unknown);
    assert(f.observations().empty());
    f.constants.converged = true;
    auto rows = f.observations();
    assert(rows.size() == 2);
    assert(rows[0].instruction == a && rows[0].lhs.kind == IntegerEvidenceKind::unknown);
    assert(rows[0].rhs.kind == IntegerEvidenceKind::constant_fact);
    assert(rows[1].instruction == b && rows[1].kind == IntegerFaultKind::signed_divide_overflow);
    f.constants.limit_reached = true;
    assert(f.observations().empty());
    f.constants.limit_reached = false;
    f.constants.temps[zero.index].state = ConstState::invalid;
    assert(f.observations().size() == 1);
}

void unsupported_and_inactive()
{
    Fixture f;
    using T = lowir::TypeKind;
    using B = lowir::BinaryOp;
    const lowir::Type i8=lowir::Type::scalar(T::I8), f32=lowir::Type::scalar(T::F32);
    const auto zero = f.literal(0);
    const auto one = f.literal(1);
    f.binary(f32, B::Div, one, zero);
    f.binary(i8, B::Div, one, f.literal(256));
    f.binary(i8, B::Div, one, f.literal(0, 1));
    f.binary(i8, B::Shl, one, f.literal(256));
    const auto copy = f.binary(i8, B::Div, one, zero);
    f.body.instructions[copy].op = lowir::Opcode::Copy;
    f.binary(i8, B::Div, one, zero, false);
    assert(f.observations().empty());
}

void native_report() {
    using namespace lowir;
    Program program;
    const auto name=[&](const char* s) { return program.names.intern(s,static_cast<unsigned>(std::strlen(s))); };
    const auto type=Type::scalar(TypeKind::I32);
    Signature signature{};
    signature.result=type; signature.first_parameter=program.parameters.size(); signature.parameter_count=1;
    Parameter param{}; param.name=name("value"); param.type=type; program.parameters.push_back(param);
    const auto symbol=program.symbol_for(name("divide"));
    program.declare_function(symbol,SymbolKind::FunctionDefinition,program.add_signature(signature));
    FunctionBuilder builder(program,symbol);
    const auto entry=builder.add_block(name("entry")); builder.place_block(entry); builder.set_insertion_block(entry);
    builder.set_current_location(DebugLocation{name("fault.cpp"),1,8,0});
    const auto value=builder.binary(BinaryOp::Div,type,Value::temp(0),builder.integer(0),name("quotient"));
    builder.ret(type,Value::temp(value)); builder.finish();
    auto facts=analyze_lowir_facts(program,Device::cpu);
    assert(facts.functions.size()==1);
    assert(facts.functions[0].integer_faults_computed && facts.functions[0].integer_faults.size()==1);
    assert(facts.functions[0].integer_faults[0].source_file=="fault.cpp");
    std::ostringstream output;
    assert(write_lowir_facts_json(output,facts,"fault"));
    assert(output.str().find("\"integerFaults\":{\"status\":\"computed\"")!=std::string::npos);
    assert(output.str().find("\"kind\":\"divide-by-zero\"")!=std::string::npos);
}
} // namespace

int main()
{
    literal_faults();
    constant_facts();
    unsupported_and_inactive();
    native_report();
}
