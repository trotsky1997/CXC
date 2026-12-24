#include "lowir_register_intervals.hpp"
#include "lowir/builder.h"
#include <cstring>
#include <cassert>

using namespace cxc::gpu_compile;
int main() {
    lowir::FunctionBody body;
    LowirLiveness liveness;
    auto empty=register_intervals(body,liveness);
    assert(empty && empty.value.intervals.empty());
    liveness.block_ids.push_back(1);
    auto inconsistent=register_intervals(body,liveness);
    assert(!inconsistent);

    lowir::Program program;
    auto name=[&](const char* text){return program.names.intern(text,static_cast<std::uint32_t>(std::strlen(text)));};
    const auto i32=lowir::Type::scalar(lowir::TypeKind::I32);
    lowir::Signature sig{};sig.result=i32;
    const auto symbol=program.symbol_for(name("intervals"));
    program.declare_function(symbol,lowir::SymbolKind::FunctionDefinition,program.add_signature(sig));
    lowir::FunctionBuilder builder(program,symbol);
    const auto entry=builder.add_block(name("entry"));
    const auto exit=builder.add_block(name("exit"));
    builder.place_block(entry);builder.place_block(exit);
    builder.set_insertion_block(entry);
    const auto tmp=builder.binary(lowir::BinaryOp::Add,i32,builder.integer(1),builder.integer(2),name("tmp"));
    auto jump=lowir::make_instruction(lowir::Opcode::Jump,lowir::Type::scalar(lowir::TypeKind::Void));
    jump.ops[0]=lowir::Value::block(exit);builder.append(jump);
    builder.set_insertion_block(exit);
    builder.ret(i32,lowir::Value::temp(tmp));builder.finish();
    const auto& actual=*program.functions[program.symbols[symbol].detail].body;
    auto live=analyze_lowir_liveness(actual,Device::cpu,64);assert(live);
    auto intervals=register_intervals(actual,live.value);assert(intervals);
    assert(intervals.value.intervals.size()==1);
    const auto& interval=intervals.value.intervals.front();
    assert(interval.value==tmp && interval.crosses_block && interval.first<interval.last);
}


