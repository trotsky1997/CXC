// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "lowir/builder.h"
#include <cstdlib>
#include <cstring>

namespace rewrite_test {
template<class T> void require(const T& condition) {if(!static_cast<bool>(condition))std::abort();}
inline lowir::NameId name(lowir::Program& p,const char* text) {
    return p.names.intern(text,static_cast<std::uint32_t>(std::strlen(text)));
}
inline lowir::SymbolId function(lowir::Program& p,bool parameter=false) {
    lowir::Signature signature{};
    signature.result=lowir::Type::scalar(lowir::TypeKind::I32);
    signature.first_parameter=static_cast<std::uint32_t>(p.parameters.size());
    if(parameter) {
        lowir::Parameter input{};input.name=name(p,"input");input.type=signature.result;
        p.parameters.push_back(input);signature.parameter_count=1;
    }
    auto symbol=p.symbol_for(name(p,"entry"));
    p.declare_function(symbol,lowir::SymbolKind::FunctionDefinition,p.add_signature(signature));
    return symbol;
}
inline lowir::FunctionBody& body(lowir::Program& p,lowir::SymbolId symbol) {
    return *p.functions[p.symbols[symbol].detail].body;
}
inline lowir::TempId unary(lowir::FunctionBuilder& b,lowir::Opcode op,lowir::Type type,
    lowir::Value value,const char* text) {
    auto inst=lowir::make_instruction(op,type);inst.ops[0]=value;
    return b.append_value(inst,type,name(b.program(),text));
}
inline bool placed(const lowir::FunctionBody& body,lowir::BlockId block,lowir::InstId target) {
    for(auto id=body.blocks[block].first;id!=lowir::kNoId;id=body.instructions[id].next) {
        if(id==target)return true;
        if(id==body.blocks[block].last)break;
    }
    return false;
}
}
