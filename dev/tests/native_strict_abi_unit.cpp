// SPDX-License-Identifier: Apache-2.0
// Direct in-memory tests of the production fixed scalar ABI boundary.
// No malformed instruction stream or object is emitted or executed.
#include "native/object/native_strict_abi.h"
#include "lowir/program.h"
#include "native/mir/mir.h"
#include <cassert>
#include <cstring>
#include <iostream>
#include <string_view>

using namespace native;
using lowir::Type;
using lowir::TypeKind;
namespace {
struct Fixture {
    lowir::Program program;
    Function mir;
    uint32_t symbol=0;
    uint32_t define(const char* name,std::initializer_list<TypeKind> args,TypeKind result) {
        lowir::Signature sig{};
        sig.first_parameter=static_cast<uint32_t>(program.parameters.size());
        sig.parameter_count=static_cast<uint32_t>(args.size());
        sig.result=Type::scalar(result);
        for(auto kind:args) {
            lowir::Parameter param{};param.type=Type::scalar(kind);program.parameters.push_back(param);
        }
        auto s=program.symbol_for(program.names.intern(name,static_cast<uint32_t>(std::strlen(name))));
        program.declare_function(s,lowir::SymbolKind::FunctionDefinition,program.add_signature(sig));
        return s;
    }
    const lowir::Signature& signature(uint32_t s) const {
        return program.signatures[program.functions[program.symbols[s].detail].signature];
    }
    void entry(uint32_t s) {
        symbol=s;mir.clear();mir.symbol=s;mir.record_abi_calls=true;
        const auto& sig=signature(s);
        mir.return_type=sig.result;
        if(sig.result.kind()!=TypeKind::Void) {
            mir.return_part_count=1;mir.return_parts[0]={RAX,0,sig.result.kind()};
        }
        const auto* parameters=program.parameters_of(sig);
        for(uint32_t p=0;p<sig.parameter_count;++p) {
            mir.params.push_back({parameters[p].name,parameters[p].type,p,1});
            mir.parts.push_back({p<6?kArgGprs[p]:kNoReg,p<6?0:static_cast<int32_t>(16+8*(p-6)),parameters[p].type.kind()});
        }
    }
    Inst& inst(Op op,TypeKind type=TypeKind::Void,std::initializer_list<Operand> args={}) {
        Inst i{};i.op=op;i.type=type;i.nops=static_cast<uint8_t>(args.size());
        unsigned n=0;for(auto arg:args)i.ops[n++]=arg;
        mir.insts.push_back(i);return mir.insts.back();
    }
    void ret(TypeKind kind) {
        if(kind==TypeKind::Void)inst(Op::Ret);
        else inst(Op::Ret,kind,{Operand::make_reg(RAX)});
    }
    void call(uint32_t target,bool tail=false) {
        const auto& sig=signature(target);uint32_t mask=0;
        for(uint32_t i=0;i<sig.parameter_count&&i<6;++i)mask|=reg_bit(kArgGprs[i]);
        const uint32_t bytes=sig.parameter_count>6?(sig.parameter_count-6)*8:0;
        const auto result=sig.result.kind();
        mir.abi_calls.push_back({target,result,static_cast<Reg>(result==TypeKind::Void?kNoReg:RAX),
            static_cast<uint8_t>(result==TypeKind::Void?0:1),mask,bytes});
        auto& c=inst(tail?Op::TailJump:Op::Call,TypeKind::Void,{Operand::make_symbol(target)});
        c.aux=mask;c.aux2=bytes;
    }
    void stack_call(uint32_t& target) {
        const auto s=define("caller",{},TypeKind::U8);
        target=define("mixed",{TypeKind::I32,TypeKind::U8,TypeKind::U32,TypeKind::I32,TypeKind::U32,
            TypeKind::I32,TypeKind::I32,TypeKind::U8},TypeKind::U8);
        entry(s);
        inst(Op::Sub,TypeKind::I64,{Operand::make_reg(RSP),Operand::make_imm(16)});
        inst(Op::Store,TypeKind::I32,{Operand::make_mem(RSP,0),Operand::make_imm(42)});
        inst(Op::Store,TypeKind::U8,{Operand::make_mem(RSP,8),Operand::make_imm(1)});
        call(target);
        inst(Op::Add,TypeKind::I64,{Operand::make_reg(RSP),Operand::make_imm(16)});
        ret(TypeKind::U8);
    }
    NativeStrictAbiResult check() {
        mir.blocks.clear();Block block{};block.first=0;block.count=static_cast<uint32_t>(mir.insts.size());
        mir.blocks.push_back(block);return ValidateNativeStrictAbi(program,symbol,mir);
    }
};
void good(const char* name,Fixture& f,std::size_t calls,std::size_t regs,std::size_t stack) {
    const auto result=f.check();
    if(!result.supported())std::cerr<<name<<": "<<result.unsupported<<" instruction "<<result.instruction<<'\n';
    assert(result.supported()&&result.functions==1&&result.calls==calls&&result.parameter_checks==regs+stack&&
           result.register_arguments==regs&&result.stack_arguments==stack&&result.stack_argument_bytes==8*stack);
    std::cout<<name<<" calls="<<result.calls<<" params="<<result.parameter_checks<<" register="<<result.register_arguments
             <<" stack="<<result.stack_arguments<<" bytes="<<result.stack_argument_bytes<<" returns="<<result.return_checks<<" PASS\n";
}
void bad(const char* name,Fixture& f,std::string_view expected) {
    const auto result=f.check();
    if(result.supported()||result.unsupported.find(expected)==std::string::npos)
        std::cerr<<name<<" expected "<<expected<<" got "<<result.unsupported<<" instruction "<<result.instruction<<'\n';
    assert(!result.supported()&&result.unsupported.find(expected)!=std::string::npos);
    std::cout<<name<<" "<<result.unsupported<<" instruction="<<result.instruction<<" PASS\n";
}
}
int main() {
    {Fixture f;auto s=f.define("caller",{},TypeKind::U32);
     auto t=f.define("first",{},TypeKind::U32),u=f.define("second",{},TypeKind::U32);
     f.entry(s);f.call(t);f.call(t);f.call(u,true);
     // Plans predate block layout. Sites must follow the final MIR order.
     std::swap(f.mir.abi_calls[0],f.mir.abi_calls[2]);
     good("reordered-repeat-tail",f,3,0,0);
     const auto proof=f.check();
     const auto& calls=proof.transfers.calls;
     assert(proof.transfers.owner==s&&calls.size()==3);
     for(unsigned i=0;i<calls.size();++i)
         assert(calls[i].instruction==i&&calls[i].target==(i==2?u:t)&&calls[i].tail==(i==2)&&
                calls[i].object_symbol==UINT32_MAX);
     f.mir.abi_calls[1].symbol=u;
     bad("same-abi-wrong-multiplicity",f,"differs from selected");
     f.mir.abi_calls[1].symbol=t;
     f.mir.abi_calls.push_back(f.mir.abi_calls[0]);
     bad("plan-without-mir",f,"lacks final MIR call");}
    {Fixture f;auto s=f.define("void",{},TypeKind::Void);f.entry(s);f.ret(TypeKind::Void);good("void-boundary",f,0,0,0);}
    {Fixture f;auto s=f.define("mixed",{TypeKind::I32,TypeKind::U32,TypeKind::U8,TypeKind::I32,TypeKind::U8,TypeKind::U32,TypeKind::I32,TypeKind::U8},TypeKind::U8);
     f.entry(s);f.ret(TypeKind::U8);good("incoming-six-reg-two-stack",f,0,6,2);}
    {Fixture f;uint32_t t;f.stack_call(t);good("actual-outgoing-stack-shape",f,1,6,2);}
    {Fixture f;auto s=f.define("caller",{},TypeKind::U32),t=f.define("callee",{TypeKind::U32},TypeKind::U32);
     f.entry(s);f.call(t,true);good("direct-tail-return",f,1,1,0);}
    {Fixture f;auto s=f.define("bad",{TypeKind::I32},TypeKind::I32);f.entry(s);f.mir.parts[0].reg=RSI;f.ret(TypeKind::I32);bad("wrong-register",f,"incoming ABI parameter");}
    {Fixture f;auto s=f.define("bad",{TypeKind::I32,TypeKind::I32,TypeKind::I32,TypeKind::I32,TypeKind::I32,TypeKind::I32,TypeKind::U8},TypeKind::I32);
     f.entry(s);f.mir.parts[6].stack=24;f.ret(TypeKind::I32);bad("wrong-incoming-stack",f,"incoming ABI parameter");}
    {Fixture f;auto s=f.define("bad",{TypeKind::U8},TypeKind::I32);f.entry(s);f.mir.parts[0].type=TypeKind::I32;f.ret(TypeKind::I32);bad("wrong-incoming-width",f,"incoming ABI parameter");}
    {Fixture f;auto s=f.define("bad",{},TypeKind::I32);f.entry(s);f.mir.return_parts[0].reg=RDX;f.ret(TypeKind::I32);bad("wrong-return-register",f,"return location");}
    {Fixture f;auto s=f.define("bad",{},TypeKind::U32);f.entry(s);f.ret(TypeKind::U8);bad("wrong-return-width",f,"MIR return payload");}
    {Fixture f;auto s=f.define("bad",{TypeKind::Ptr},TypeKind::I32);f.entry(s);f.ret(TypeKind::I32);bad("unknown-pointer-param",f,"ABI parameter outside");}
    {Fixture f;auto s=f.define("bad",{},TypeKind::I32);f.entry(s);f.program.signatures[f.program.functions[f.program.symbols[s].detail].signature].boundary.arity=ir_model::CAM_VARIADIC;f.ret(TypeKind::I32);bad("variadic-boundary",f,"ABI signature outside");}
    {Fixture f;uint32_t t;f.stack_call(t);f.program.symbols[t].kind=lowir::SymbolKind::FunctionDeclaration;bad("unknown-external",f,"owned function symbol");}
    {Fixture f;uint32_t t;f.stack_call(t);f.mir.abi_calls[0].return_register=RDX;bad("wrong-outgoing-return-location",f,"outgoing ABI call plan");}
    {Fixture f;uint32_t t;f.stack_call(t);f.mir.abi_calls.clear();bad("missing-plan",f,"differs from selected");}
    {Fixture f;uint32_t t;f.stack_call(t);f.mir.insts[3].aux^=reg_bit(RDI);bad("wrong-call-mask",f,"differs from selected");}
    {Fixture f;uint32_t t;f.stack_call(t);f.mir.insts[3].aux2=8;bad("wrong-call-stack-count",f,"differs from selected");}
    {Fixture f;uint32_t t;f.stack_call(t);f.mir.insts[3].sub=0x40;bad("unproved-variadic-mask",f,"nondefault MIR call");}
    {Fixture f;uint32_t t;f.stack_call(t);f.mir.insts[0].ops[1].imm=32;f.mir.insts[4].ops[1].imm=32;bad("wrong-reserved-area",f,"stack reservation mismatch");}
    {Fixture f;uint32_t t;f.stack_call(t);f.mir.insts[1].type=TypeKind::U8;bad("truncated-outgoing-stack-payload",f,"argument store width");}
    {Fixture f;uint32_t t;f.stack_call(t);f.mir.insts[2].ops[0].disp=0;bad("overlap-stack-store",f,"unique fixed slot");}
    {Fixture f;uint32_t t;f.stack_call(t);f.mir.insts[4].ops[1].imm=32;bad("wrong-stack-restoration",f,"restoration mismatch");}
    {Fixture f;auto s=f.define("bad",{},TypeKind::I32);f.entry(s);f.mir.preserve_mask=reg_bit(RAX);f.ret(TypeKind::I32);bad("noncallee-preserve-plan",f,"callee-save frame");}
    {Fixture f;auto s=f.define("bad",{},TypeKind::I32);f.entry(s);f.mir.preserve_mask=reg_bit(RBX);f.mir.stack_size=16;f.mir.preserve_offset=-8;f.ret(TypeKind::I32);bad("save-area-offset",f,"callee-save frame");}
    {Fixture f;auto s=f.define("bad",{},TypeKind::I32);f.entry(s);f.inst(Op::StackAlloc);f.ret(TypeKind::I32);bad("dynamic-stack-unsupported",f,"dynamic ABI stack");}
    {Fixture f;auto s=f.define("caller",{},TypeKind::I32),t=f.define("callee",{},TypeKind::U8);f.entry(s);f.call(t,true);bad("tail-result-mismatch",f,"tail call stack or return");}
    {Fixture f;uint32_t t;f.stack_call(t);f.mir.insts[3].ops[0]=Operand::make_reg(RAX);bad("indirect-call-unknown",f,"nondefault MIR call");}
}
