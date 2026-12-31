// SPDX-License-Identifier: Apache-2.0
// Diagnostic-only own boundary, synthetic actual ABI/MIR inputs; no emission.
#include "native/object/native_strict_abi.h"
#include "lowir/program.h"
#include "native/mir/mir.h"
#include <cassert>
#include <iostream>
using namespace native;
using lowir::Type;
using lowir::TypeKind;
namespace {
struct Fixture {
    lowir::Program program;
    Function mir;
    uint32_t symbol=0;
    NativeStrictExpectedProviderAbiIdentity identity;
    Fixture() {
        program.target=target_model::Target::Linux;
        lowir::Signature sig{};
        sig.result=Type::scalar(TypeKind::Void);sig.parameter_count=2;
        lowir::Parameter out{};out.type=Type::pointer(8);
        out.pass=ir_model::PPM_INDIRECT_RESULT;out.alias=ir_model::PALM_EXCLUSIVE_RESULT;out.object_bytes=24;
        lowir::Parameter value{};value.type=Type::scalar(TypeKind::I64);
        program.parameters.push_back(out);program.parameters.push_back(value);
        symbol=program.symbol_for(program.names.intern("provider",8));
        program.declare_function(symbol,lowir::SymbolKind::FunctionDefinition,program.add_signature(sig));
        program.symbols[symbol].metadata.binding=ir_model::SBM_STRONG;
        identity.function=symbol;
        mir.symbol=symbol;mir.record_abi_calls=true;mir.return_type=sig.result;
        for(unsigned i=0;i<2;++i) {
            const auto& arg=program.parameters[i];
            mir.params.push_back({arg.name,arg.type,i,1});
            mir.parts.push_back({kArgGprs[i],0,arg.type.kind()});
        }
        mir.stack_size=16;
        Inst save{};save.op=Op::Store;save.type=TypeKind::Ptr;save.nops=2;
        save.ops[0]=Operand::make_frame(-8);save.ops[1]=Operand::make_reg(RDI);mir.insts.push_back(save);
        Inst load{};load.op=Op::Load;load.type=TypeKind::Ptr;load.nops=2;
        load.ops[0]=Operand::make_reg(RAX);load.ops[1]=Operand::make_frame(-8);mir.insts.push_back(load);
        Inst ret{};ret.op=Op::Ret;ret.type=TypeKind::Void;ret.nops=1;ret.ops[0]=Operand::make_reg(RAX);mir.insts.push_back(ret);
    }
    NativeStrictAbiResult check(bool selected=true) {
        mir.blocks.clear();Block block{};block.first=0;block.count=mir.insts.size();
        mir.blocks.push_back(block);
        return ValidateNativeStrictAbi(program,symbol,mir,nullptr,selected?&identity:nullptr);
    }
};
template<class Mutate>void reject(Mutate m){Fixture f;m(f);assert(!f.check().supported());}
}
int main() {
    Fixture f;
    auto r=f.check();
    assert(r.supported()&&r.functions==1&&r.calls==0&&r.parameter_checks==2&&
           r.return_checks==2&&r.register_arguments==2&&r.stack_arguments==0&&r.stack_argument_bytes==0);
    assert(!f.check(false).supported()); // unchanged generic boundary
    reject([](auto& f){f.identity.function=UINT32_MAX;});
    reject([](auto& f){f.program.parameters[0].pass=ir_model::PPM_DIRECT;});
    reject([](auto& f){f.program.parameters[0].alias=ir_model::PALM_DEFAULT;});
    reject([](auto& f){f.program.parameters[0].object_bytes=16;});
    reject([](auto& f){f.program.parameters[0].type=Type::pointer(4);});
    reject([](auto& f){f.program.parameters[0].classes=1;});
    reject([](auto& f){f.program.parameters[1].type=Type::scalar(TypeKind::I32);});
    reject([](auto& f){f.program.parameters[1].object_bytes=8;});
    reject([](auto& f){f.mir.parts[0].reg=RSI;});
    reject([](auto& f){f.mir.parts[1].type=TypeKind::I32;});
    reject([](auto& f){f.mir.return_part_count=1;});
    reject([](auto& f){f.mir.stack_size=8;});
    reject([](auto& f){f.mir.abi_calls.push_back({});});
    reject([](auto& f){Inst call{};call.op=Op::Call;f.mir.insts.insert(f.mir.insts.begin(),call);});
    reject([](auto& f){Inst tail{};tail.op=Op::TailJump;f.mir.insts.insert(f.mir.insts.begin(),tail);});
    reject([](auto& f){f.mir.insts.push_back(f.mir.insts[0]);});
    reject([](auto& f){f.mir.insts[0].ops[1]=Operand::make_reg(RSI);});
    reject([](auto& f){f.mir.insts[1].ops[1]=Operand::make_frame(-16);});
    reject([](auto& f){f.mir.insts[2].nops=0;});
    std::cout<<"provider own diagnostic ABI 1 shape + generic refusal + 19 mutations\n";
}
