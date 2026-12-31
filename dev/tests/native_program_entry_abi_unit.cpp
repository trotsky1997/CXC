// SPDX-License-Identifier: Apache-2.0
// Synthetic actual-shaped MIR and numeric Program identities, no target.
#include "native/object/native_program_entry_abi.hpp"
#include <cassert>
#include <iostream>
using namespace native;
using namespace cxc::gpu_compile;
using lowir::Type;using lowir::TypeKind;
namespace {
struct Fixture {
    lowir::Program program;
    NativeProgramCallerAbiSeal seal;
    NativeProgramSelectedAbiObservation selected;
    NativeProgramPhysicalAbiObservation physical;
    std::array<Function,5> mirs{};
    std::vector<MachineFunctionRange> ranges;
    Fixture() {
        program.symbol_for(program.names.intern("layout",6));
        seal.error=nullptr;seal.count=8;seal.caller=4;seal.provider_machine.error=nullptr;seal.layout.error=nullptr;
        const unsigned calls[]={3,5,3,5,1,5,2,5};
        for(unsigned id=1;id<=5;++id) {
            lowir::Signature sig{};sig.first_parameter=program.parameters.size();
            const bool provider=id<=3,caller=id==4;
            sig.result=Type::scalar(provider?TypeKind::Void:caller?TypeKind::I32:TypeKind::U8);
            sig.parameter_count=provider?2:caller?0:1;
            if(!caller) {
                lowir::Parameter p{};p.type=Type::pointer(8);p.object_bytes=24;
                if(provider){p.pass=ir_model::PPM_INDIRECT_RESULT;p.alias=ir_model::PALM_EXCLUSIVE_RESULT;}
                program.parameters.push_back(p);
                if(provider){lowir::Parameter value{};value.type=Type::scalar(TypeKind::I64);program.parameters.push_back(value);}
            }
            const auto name=std::string("function")+std::to_string(id);
            auto symbol=program.symbol_for(program.names.intern(name.data(),name.size()));assert(symbol==id);
            const auto signature=program.add_signature(sig);
            program.declare_function(symbol,lowir::SymbolKind::FunctionDefinition,signature);
            program.symbols[symbol].metadata.binding=id==5?ir_model::SBM_WEAK:ir_model::SBM_STRONG;
            auto& mir=mirs[id-1];mir.symbol=id;mir.record_abi_calls=true;mir.return_type=sig.result;
            for(unsigned i=0;i<sig.parameter_count;++i) {
                const auto& p=program.parameters[sig.first_parameter+i];
                mir.params.push_back({p.name,p.type,i,1});mir.parts.push_back({i?RSI:RDI,0,p.type.kind()});
            }
            if(!provider){mir.return_part_count=1;mir.return_parts[0]={RAX,0,sig.result.kind()};}
            if(caller) {
                mir.stack_size=96;
                for(unsigned i=0;i<8;++i) {
                    Inst call{};call.op=Op::Call;call.type=TypeKind::Void;call.nops=1;call.ops[0]=Operand::make_symbol(calls[i]);
                    mir.insts.push_back(call);AbiCallBoundary plan{};plan.symbol=calls[i];mir.abi_calls.push_back(plan);
                }
            }
            if(provider) {
                mir.stack_size=16;
                Inst save{};save.op=Op::Store;save.type=TypeKind::Ptr;save.nops=2;
                save.ops[0]=Operand::make_frame(-8);save.ops[1]=Operand::make_reg(RDI);mir.insts.push_back(save);
                Inst load{};load.op=Op::Load;load.type=TypeKind::Ptr;load.nops=2;
                load.ops[0]=Operand::make_reg(RAX);load.ops[1]=Operand::make_frame(-8);mir.insts.push_back(load);
            }
            for(unsigned i=0;i<(caller?5u:1u);++i){
                Inst ret{};ret.op=Op::Ret;ret.type=sig.result.kind();
                ret.nops=1;ret.ops[0]=Operand::make_reg(RAX);
                mir.insts.push_back(ret);
            }
            Block b{};b.count=mir.insts.size();mir.blocks.push_back(b);
            if(provider)seal.provider_machine.rows[id-1].symbol=id;
            for(unsigned j=0;j<8;++j)if(calls[j]==id) {
                seal.sites[j].callee=id;seal.sites[j].provider=j%2==0;seal.sites[j].signature=signature;
            }
            ranges.push_back({id,id+10,1,id*32,16});
            physical.layout_elf.decoded_rows[id-1]={id,id+10,id+20};
        }
        selected.error=nullptr;selected.caller=4;selected.calls=8;
        physical.error.clear();physical.provider_machine.error=nullptr;physical.provider_machine.echoes=3;physical.layout_elf.error.clear();
        physical.layout_elf.exact_image_retained=true;physical.layout_elf.image_reused=true;physical.layout_elf.decoded_functions=5;physical.frame_bytes=96;
    }
    NativeProgramEntryAbiRow row(unsigned id){return observe_native_program_entry_abi(program,seal,id,mirs[id-1]);}
    NativeProgramEntryAbiCollection rows(){
        NativeProgramEntryAbiCollection entries;
        for(unsigned id=1;id<=5;++id)collect_native_program_entry_abi(entries,row(id));
        return entries;
    }
    NativeProgramEntryAbiObservation run(){return reconcile_native_program_entry_abi(seal,selected,physical,ranges,rows());}
};
template<class M>void reject(M m){Fixture f;m(f);assert(!f.run().observed());}
}
int main(){
    Fixture f;auto r=f.run();assert(r.observed()&&r.definitions==5&&r.parameters==7&&r.returns==9&&r.direct_calls==8&&
        r.placed_decoded==5&&r.hidden_result_echo_unproved==0&&r.hidden_result_echo_observed==3);
    assert(f.row(1).role==NativeProgramEntryRole::provider&&f.row(5).role==NativeProgramEntryRole::tag&&
        f.row(4).role==NativeProgramEntryRole::caller);
    auto rows=f.rows();std::swap(rows.rows[0],rows.rows[4]);
    assert(reconcile_native_program_entry_abi(f.seal,f.selected,f.physical,f.ranges,rows).observed());
    collect_native_program_entry_abi(rows,f.row(1));assert(!reconcile_native_program_entry_abi(f.seal,f.selected,f.physical,f.ranges,rows).observed());
    reject([](auto& f){f.seal.layout.error="no-layout";});
    reject([](auto& f){f.program.parameters[0].pass=ir_model::PPM_DIRECT;});
    reject([](auto& f){f.program.parameters[0].alias=ir_model::PALM_DEFAULT;});
    reject([](auto& f){f.program.parameters[0].object_bytes=16;});
    reject([](auto& f){f.program.parameters[0].shape.reserved=1;});
    reject([](auto& f){f.program.parameters[1].type=Type::scalar(TypeKind::I32);});
    reject([](auto& f){f.mirs[0].parts[0].reg=RSI;});
    reject([](auto& f){f.mirs[0].parts[0].stack=16;});
    reject([](auto& f){f.mirs[0].parts[1].type=TypeKind::I32;});
    reject([](auto& f){f.mirs[0].record_abi_calls=false;});
    reject([](auto& f){f.mirs[0].return_part_count=1;});
    reject([](auto& f){f.mirs[0].stack_size=0;});
    reject([](auto& f){f.mirs[0].preserve_mask=reg_bit(RBX);});
    reject([](auto& f){f.mirs[0].insts[0].op=Op::TailJump;});
    reject([](auto& f){f.mirs[0].insts[0].op=Op::StackAlloc;});
    reject([](auto& f){f.mirs[4].return_parts[0].reg=RSI;});
    reject([](auto& f){f.mirs[4].return_type=Type::scalar(TypeKind::I64);});
    reject([](auto& f){f.mirs[3].stack_size=80;});
    reject([](auto& f){f.mirs[3].abi_calls[0].stack_bytes=8;});
    reject([](auto& f){f.mirs[3].blocks[0].count--;});
    reject([](auto& f){f.physical.layout_elf.decoded_rows[0].placed=99;});
    {Fixture retained;retained.physical.layout_elf.image_reused=false;assert(retained.run().observed());}
    reject([](auto& f){f.physical.layout_elf.exact_image_retained=false;});
    reject([](auto& f){f.mirs[0].insts[0].ops[1]=Operand::make_reg(RSI);});
    reject([](auto& f){f.mirs[0].insts[0].ops[0]=Operand::make_frame(-16);});
    reject([](auto& f){f.mirs[0].insts[1].ops[0]=Operand::make_reg(RCX);});
    reject([](auto& f){f.mirs[0].insts[1].ops[1]=Operand::make_frame(-16);});
    reject([](auto& f){f.mirs[0].insts[2].nops=0;});
    reject([](auto& f){f.physical.provider_machine.echoes=2;});
    std::cout<<"same Program entry ABI 3 shapes (including private retained) + duplicate +28 mutations\n";
}
