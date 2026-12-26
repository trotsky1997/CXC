// SPDX-License-Identifier: Apache-2.0
// Independent ordinary x86-64 SysV call boundary witness using the actual planner.
#include "native/select/call_abi.h"
#include "native/backend_error.h"
#include "lowir/object_classes.h"
#include <array>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

namespace {
using namespace native;
using lowir::Type;
using lowir::TypeKind;
void require(bool ok,const char* message) {
    if (!ok) { std::cerr<<"ABI plan assertion: "<<message<<'\n';std::exit(1); }
}
const ArgPart& arg(const CallLayout& l,unsigned i,unsigned part=0) {
    require(i<l.args.size() && part<l.args[i].part_count,"argument part exists");
    return l.parts.at(l.args[i].first_part+part);
}
void check_reg(const CallLayout& l,unsigned i,Reg r,unsigned part=0) {
    require(arg(l,i,part).reg==r,"argument register identity");
}
void check_stack(const CallLayout& l,unsigned i,int32_t offset,uint32_t size) {
    require(l.args[i].cls==ArgClass::Memory && l.args[i].part_count==1 &&
            arg(l,i).reg==kNoReg && arg(l,i).stack==offset && arg(l,i).size==size,
            "whole stack argument offset and width");
}
}

int main() {
    using namespace native;
    using namespace lowir;
    const Type integer=Type::scalar(TypeKind::I64);
    const Type real=Type::scalar(TypeKind::F64);
    CallLayout plan;
    std::vector<Type> values(8,integer);
    classify_call(values.data(),nullptr,8,8,integer,0,plan);
    require(plan.args.size()==8 && plan.gprs==6 && plan.xmms==0 && plan.stack_bytes==16,"eight integer args");
    for(unsigned i=0;i<6;++i)check_reg(plan,i,kArgGprs[i]);
    check_stack(plan,6,0,8);check_stack(plan,7,8,8);
    require(plan.result==ArgClass::Gpr && plan.result_parts==1 && plan.result_part[0].reg==RAX,"integer return register");
    std::cout<<"gp8 regs=6 stack=2 bytes=16 return=rax\n";

    values.assign(9,real);
    classify_call(values.data(),nullptr,9,9,real,0,plan);
    require(plan.args.size()==9 && plan.gprs==0 && plan.xmms==8 && plan.stack_bytes==8 && plan.result==ArgClass::Xmm,
            "nine SSE args and SSE result");
    for(unsigned i=0;i<8;++i)check_reg(plan,i,static_cast<Reg>(XMM0+i));
    check_stack(plan,8,0,8);
    std::cout<<"fp9 regs=8 stack=1 bytes=8 return=xmm\n";

    values.clear();
    for(unsigned i=0;i<7;++i){values.push_back(integer);values.push_back(real);}
    values.push_back(real);values.push_back(real);
    classify_call(values.data(),nullptr,16,16,real,0,plan);
    require(plan.gprs==6 && plan.xmms==8 && plan.stack_bytes==16,"independent GP and SSE exhaustion");
    for(unsigned i=0;i<6;++i){check_reg(plan,2*i,kArgGprs[i]);check_reg(plan,2*i+1,static_cast<Reg>(XMM0+i));}
    check_stack(plan,12,0,8);check_reg(plan,13,XMM6);check_reg(plan,14,XMM7);check_stack(plan,15,8,8);
    std::cout<<"mixed16 gp=6 xmm=8 stack=2 bytes=16\n";

    const auto mixed=Type::object(16,3);
    const uint8_t mixed_classes=object_classes_value(AC_SSE,AC_INTEGER);
    std::array<Type,2> pair{mixed,integer};
    std::array<uint8_t,2> pair_classes{mixed_classes,0};
    classify_call(pair.data(),pair_classes.data(),2,2,mixed,mixed_classes,plan);
    require(plan.gprs==2 && plan.xmms==1 && plan.stack_bytes==0 &&
            plan.args[0].cls==ArgClass::Mixed && plan.args[0].part_count==2,"mixed eightbyte argument");
    check_reg(plan,0,XMM0,0);check_reg(plan,0,RDI,1);check_reg(plan,1,RSI);
    require(arg(plan,0,0).offset==0 && arg(plan,0,1).offset==8 &&
            arg(plan,0,0).size==8 && arg(plan,0,1).size==8,"mixed argument exact part offsets");
    require(plan.result==ArgClass::Mixed && plan.result_parts==2 &&
            plan.result_part[0].reg==XMM0 && plan.result_part[0].offset==0 &&
            plan.result_part[1].reg==RAX && plan.result_part[1].offset==8 && !plan.sret,"mixed return");
    std::cout<<"mixed-object param=xmm0,rdi return=xmm0,rax\n";

    values.assign(6,integer);values.push_back(mixed);values.push_back(real);
    std::vector<uint8_t> classes(8,0);classes[6]=mixed_classes;
    classify_call(values.data(),classes.data(),8,8,real,0,plan);
    require(plan.gprs==6 && plan.xmms==1 && plan.stack_bytes==16,"mixed object wholly spills");
    check_stack(plan,6,0,16);check_reg(plan,7,XMM0);
    std::cout<<"mixed-rollback stack=16 trailing_fp=xmm0\n";

    const uint8_t memory=ir_model::OC_STATED|ir_model::OC_MEMORY;
    const auto wide=Type::object(24,3);
    pair={wide,integer};pair_classes={memory,0};
    classify_call(pair.data(),pair_classes.data(),2,2,wide,memory,plan);
    require(plan.sret && plan.result==ArgClass::Memory && plan.gprs==2 && plan.xmms==0 && plan.stack_bytes==24,
            "hidden destination pointer consumes rdi");
    check_stack(plan,0,0,24);check_reg(plan,1,RSI);
    std::cout<<"wide-result sret=rdi stack_arg=24 following_integer=rsi\n";

    const auto large=Type::object(128,3);
    pair={large,integer};pair_classes={memory,0};
    classify_call(pair.data(),pair_classes.data(),2,2,integer,0,plan);
    require(!plan.sret && plan.gprs==1 && plan.xmms==0 && plan.stack_bytes==128 &&
            plan.result==ArgClass::Gpr && plan.result_part[0].reg==RAX,"large memory argument");
    check_stack(plan,0,0,128);check_reg(plan,1,RDI);
    require(plan.object_eightbyte_visits==0 && plan.memory_arguments==1,"whole-memory argument needs no per-eightbyte visits");
    std::cout<<"large-byval stack=128 following_integer=rdi\n";

    // Controlled typed resource refusal; no object storage is allocated and
    // no malformed object/executable is generated or executed.
    const Type oversized=Type::object(0x7fff0001,3);
    bool refused=false;
    try { classify_call(&oversized,&memory,1,1,integer,0,plan); }
    catch(const BackendError& e) {
        refused=std::string(e.what()).find("object larger than the 32-bit displacement range")!=std::string::npos;
        std::cout<<"resource-boundary "<<e.what()<<'\n';
    }
    require(refused,"oversized actual typed object rejected");
    // Two individually permitted typed memory arguments that cannot
    // jointly fit the signed native stack displacement area. The
    // unstated object classes use the existing whole-memory-by-size rule;
    // no enormous per-eightbyte iteration or storage allocation is needed.
    const Type half=Type::object(0x40000000,3);
    pair={half,half};
    refused=false;
    try { classify_call(pair.data(),nullptr,2,2,integer,0,plan); }
    catch(const BackendError& e) {
        refused=std::string(e.what()).find("ABI stack argument area exceeds 32-bit displacement range")!=std::string::npos;
        std::cout<<"resource-boundary "<<e.what()<<'\n';
    }
    require(refused,"cumulative ABI stack displacement rejected");
    const Type excessive_alignment=Type::object(128,31);
    refused=false;
    try { classify_call(&excessive_alignment,&memory,1,1,integer,0,plan); }
    catch(const BackendError& e) {
        refused=std::string(e.what()).find("object alignment larger than the 32-bit displacement range")!=std::string::npos;
        std::cout<<"resource-boundary "<<e.what()<<'\n';
    }
    require(refused,"excessive object alignment rejected");
    std::cout<<"S12_CALL_ABI_TRACE_UNIT_PASS plans=7 rejected_resource=3\n";
}

