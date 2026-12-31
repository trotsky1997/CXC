#include "gpu_compile/lowir_liveness.hpp"
#include "lowir/builder.h"

#include <cstdlib>
#include <cstring>
#include <vector>

using namespace cxc::gpu_compile;

namespace {

template<class T> void require(const T& value)
{
    if (!static_cast<bool>(value)) std::abort();
}

// Compare the existing expected rows without depending on a general vector
// relational operator in the selected finite Native SDK.
using Ids = std::vector<std::uint32_t>;
bool same_ids(const Ids& a, const Ids& b)
{
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i)
        if (a[i] != b[i]) return false;
    return true;
}
bool same_rows(const std::vector<Ids>& a, const std::vector<Ids>& b)
{
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i)
        if (!same_ids(a[i], b[i])) return false;
    return true;
}

lowir::NameId name(lowir::Program& p, const char* text)
{
    return p.names.intern(text, static_cast<std::uint32_t>(std::strlen(text)));
}

lowir::SymbolId make_function(lowir::Program& p, bool parameter)
{
    lowir::Signature sig{};
    sig.first_parameter = static_cast<std::uint32_t>(p.parameters.size());
    sig.result = lowir::Type::scalar(lowir::TypeKind::I32);
    if (parameter) {
        lowir::Parameter arg{};
        arg.name = name(p, "condition");
        arg.type = lowir::Type::scalar(lowir::TypeKind::I1);
        p.parameters.push_back(arg);
        sig.parameter_count = 1;
    }
    const auto id = p.symbol_for(name(p, "fixture"));
    p.declare_function(id, lowir::SymbolKind::FunctionDefinition, p.add_signature(sig));
    return id;
}

lowir::InstId append_phi(lowir::FunctionBuilder& b, lowir::Type type,
                         lowir::TempId result, const std::vector<lowir::Value>& pairs)
{
    auto inst = lowir::make_instruction(lowir::Opcode::Phi, type);
    inst.extra_first = b.add_operands(pairs.data(), static_cast<std::uint32_t>(pairs.size()));
    inst.extra_count = static_cast<std::uint32_t>(pairs.size());
    const auto id = b.append(inst);
    b.bind(result, type, id);
    return id;
}

void branch_loop_phi()
{
    lowir::Program p;
    const auto symbol = make_function(p, true);
    lowir::FunctionBuilder b(p, symbol);
    const auto entry = b.add_block(name(p, "entry"));
    const auto left = b.add_block(name(p, "left"));
    const auto right = b.add_block(name(p, "right"));
    const auto merge = b.add_block(name(p, "merge"));
    const auto loop = b.add_block(name(p, "loop"));
    const auto exit = b.add_block(name(p, "exit"));
    // Place blocks in an order different from their creation order.
    for (auto id : {entry, right, left, merge, loop, exit}) b.place_block(id);
    const auto i32 = lowir::Type::scalar(lowir::TypeKind::I32);
    const auto merged = b.add_temp(name(p, "merged"));
    const auto carried = b.add_temp(name(p, "carried"));
    b.set_insertion_block(entry);
    b.branch(lowir::Value::temp(0), left, right);
    b.set_insertion_block(left);
    const auto x = b.binary(lowir::BinaryOp::Add, i32, b.integer(10), b.integer(2), name(p, "x"));
    auto jump = [&](lowir::BlockId target) {
        auto inst = lowir::make_instruction(lowir::Opcode::Jump, lowir::Type::scalar(lowir::TypeKind::Void));
        inst.ops[0] = lowir::Value::block(target);
        b.append(inst);
    };
    jump(merge);
    b.set_insertion_block(right);
    jump(merge);
    b.set_insertion_block(merge);
    append_phi(b, i32, merged, {lowir::Value::block(left), lowir::Value::temp(x),
                              lowir::Value::block(right), b.integer(3)});
    jump(loop);
    b.set_insertion_block(loop);
    append_phi(b, i32, carried, {lowir::Value::block(merge), lowir::Value::temp(merged),
                               lowir::Value::block(loop), lowir::Value::temp(carried)});
    b.branch(lowir::Value::temp(0), loop, exit);
    b.set_insertion_block(exit);
    b.ret(i32, lowir::Value::temp(carried));
    b.finish();

    const auto& body = *p.functions[p.symbols[symbol].detail].body;
    const auto result = analyze_lowir_liveness(body, Device::cpu, 64);
    require(result);
    require(result.used == Device::cpu && result.value.rounds > 0);
    require(same_ids(result.value.block_ids, {entry, right, left, merge, loop, exit}));
    using Set = std::vector<lowir::TempId>;
    const std::vector<Set> expected_in = {{0}, {0}, {0}, {0}, {0}, {carried}};
    const std::vector<Set> expected_out = {{0}, {0}, {0, x}, {0, merged}, {0, carried}, {}};
    require(same_rows(result.value.live_in, expected_in));
    require(same_rows(result.value.live_out, expected_out));
    const auto limited = analyze_lowir_liveness(body, Device::cpu, 0);
    require(!limited && !limited.error.empty());
}

void slices_and_kills()
{
    lowir::Program p;
    const auto symbol = make_function(p, false);
    lowir::FunctionBuilder b(p, symbol);
    const auto entry = b.add_block(name(p, "entry"));
    const auto exit = b.add_block(name(p, "exit"));
    b.place_block(entry);
    b.place_block(exit);
    b.set_insertion_block(entry);
    const auto i32 = lowir::Type::scalar(lowir::TypeKind::I32);
    std::vector<lowir::TempId> temps;
    for (unsigned i = 0; i < 70; ++i)
        temps.push_back(b.binary(lowir::BinaryOp::Add, i32, b.integer(i), b.integer(1), name(p, "value")));
    auto jump = lowir::make_instruction(lowir::Opcode::Jump, lowir::Type::scalar(lowir::TypeKind::Void));
    jump.ops[0] = lowir::Value::block(exit);
    b.append(jump);
    b.set_insertion_block(exit);
    auto sum = temps[0];
    for (std::size_t i = 1; i < temps.size(); ++i)
        sum = b.binary(lowir::BinaryOp::Add, i32, lowir::Value::temp(sum),
                       lowir::Value::temp(temps[i]), name(p, "sum"));
    b.ret(i32, lowir::Value::temp(sum));
    b.finish();
    const auto& body = *p.functions[p.symbols[symbol].detail].body;
    const auto result = analyze_lowir_liveness(body, Device::cpu, 256);
    require(result);
    require(result.value.live_in[0].empty());
    require(same_ids(result.value.live_out[0], temps));
    require(same_ids(result.value.live_in[1], temps));
    require(result.value.live_out[1].empty());
    // Actual synchronous CPU waves: exit generation, edge propagation,
    // and final unchanged entry transfer killed by the definitions.
    require(result.value.rounds == 3);
    const auto limited = analyze_lowir_liveness(body, Device::cpu, 2);
    require(!limited && !limited.error.empty());
}

void zero_temp_slice()
{
    lowir::Program p;
    const auto symbol = make_function(p, false);
    lowir::FunctionBuilder b(p, symbol);
    const auto entry = b.add_block(name(p, "entry"));
    b.place_block(entry);
    b.set_insertion_block(entry);
    const auto i32 = lowir::Type::scalar(lowir::TypeKind::I32);
    b.ret(i32, b.integer(0));
    b.finish();
    const auto& body = *p.functions[p.symbols[symbol].detail].body;
    require(body.temps.empty());
    const auto result = analyze_lowir_liveness(body, Device::cpu, 1);
    require(result && result.used == Device::cpu && result.value.rounds == 1);
    require(same_ids(result.value.block_ids, {entry}));
    require(result.value.live_in.size() == 1 && result.value.live_in[0].empty());
    require(result.value.live_out.size() == 1 && result.value.live_out[0].empty());
    const auto limited = analyze_lowir_liveness(body, Device::cpu, 0);
    require(!limited && !limited.error.empty());
}

void indirect_rejected()
{
    lowir::Program p;
    const auto symbol = make_function(p, false);
    lowir::FunctionBuilder b(p, symbol);
    const auto entry = b.add_block(name(p, "entry"));
    b.place_block(entry);
    b.set_insertion_block(entry);
    b.append(lowir::make_instruction(lowir::Opcode::IndirectJump, lowir::Type::scalar(lowir::TypeKind::Void)));
    b.finish();
    const auto result = analyze_lowir_liveness(*p.functions[p.symbols[symbol].detail].body, Device::cpu, 32);
    require(!result && !result.error.empty());
}

} // namespace

int main()
{
    branch_loop_phi();
    slices_and_kills();
    zero_temp_slice();
    indirect_rejected();
}
