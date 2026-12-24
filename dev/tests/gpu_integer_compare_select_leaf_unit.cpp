// SPDX-License-Identifier: Apache-2.0
#include "gpu_compile/lowir_leaf_codegen.hpp"
#include "native/object/gpu_leaf.h"
#include "lowir/builder.h"
#include <cassert>
#include <cstring>
#include <vector>

namespace {
lowir::NameId name(lowir::Program& program,const char* value) {
    return program.names.intern(value,static_cast<unsigned>(std::strlen(value)));
}

void compare_select(unsigned width, unsigned arity) {
    using namespace lowir;
    using namespace cxc::gpu_compile;
    Program program;
    program.target=native::Target::Linux;
    const auto type=Type::scalar(width==64 ? TypeKind::I64 : TypeKind::I32);
    Signature sig{};
    sig.result=type;
    sig.first_parameter=program.parameters.size();
    sig.parameter_count=arity;
    const char* arg_names[]{"a","b","c","d"};
    for(unsigned index=0;index<arity;++index) {
        Parameter parameter{};
        parameter.name=name(program,arg_names[index]);
        parameter.type=type;
        program.parameters.push_back(parameter);
    }
    const auto symbol=program.symbol_for(name(program,"compare_select"));
    program.declare_function(symbol,SymbolKind::FunctionDefinition,program.add_signature(sig));
    FunctionBuilder builder(program,symbol);
    const auto block=builder.add_block(name(program,"entry"));
    builder.place_block(block);
    builder.set_insertion_block(block);
    const auto file=name(program,"compare-select.cpp");
    builder.set_current_location(DebugLocation{file,7,3,0});
    auto compare=make_instruction(Opcode::Compare,type);
    compare.sub=static_cast<std::uint8_t>(ComparePredicate::Lt);
    compare.ops[0]=Value::temp(0);
    compare.ops[1]=Value::temp(1);
    const auto condition=builder.append_value(compare,Type::scalar(TypeKind::I64),name(program,"condition"));
    builder.set_current_location(DebugLocation{file,8,3,0});
    auto select=make_instruction(Opcode::Select,type);
    select.ops[0]=Value::temp(condition);
    select.ops[1]=Value::temp(arity==4 ? 2 : 0);
    select.ops[2]=Value::temp(arity==4 ? 3 : 2);
    const auto selected=builder.append_value(select,type,name(program,"selected"));
    builder.set_current_location(DebugLocation{file,9,3,0});
    builder.ret(type,Value::temp(selected));
    builder.finish();

    const auto leaf=::gpu_compile::describe_leaf(program,symbol);
    assert(leaf.status==::gpu_compile::LeafStatus::Ok);
    assert(leaf.kind==::gpu_compile::LeafKind::IntegerCompareSelect);
    assert(leaf.integer_compare_select.arity==arity && leaf.integer_compare_select.width==width);
    auto code=native::generate_leaf_object_code(program,symbol,native::Target::Linux,Device::cpu);
    assert(code.state==native::LeafObjectState::Ready && code.used==Device::cpu);
    assert(code.lowir_instructions==3 && code.return_instructions==1);
    const auto encoded=encode_integer_compare_select({
        CompareTarget::x86_64,CompareAbi::sysv,CompareOp::lt,
        static_cast<std::uint8_t>(width),static_cast<std::uint8_t>(arity)});
    assert(code.bytes==std::vector<std::uint8_t>(encoded.bytes,encoded.bytes+encoded.size));
    assert(code.locations.size()==3);
    assert(code.locations[0].location.line==7 && code.locations[0].offset==0);
    assert(code.locations[1].location.line==8 && code.locations[1].offset==(width==64 ? 6 : 4));
    assert(code.locations[2].location.line==9 && code.locations[2].offset==code.bytes.size()-1);
    const auto automatic=native::generate_leaf_object_code(program,symbol,native::Target::Linux,Device::automatic);
    assert(automatic.state==native::LeafObjectState::Ready && automatic.bytes==code.bytes);
}
}
int main() {
    for(unsigned width : {32u,64u})
        for(unsigned arity : {3u,4u}) compare_select(width,arity);
}
