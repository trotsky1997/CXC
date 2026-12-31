// SPDX-License-Identifier: Apache-2.0
// Synthetic exact selected MIR plan/identity inputs. Never executed target.
#include "native/object/native_program_caller_abi.hpp"
#include <cassert>
#include <iostream>
using namespace native;
using namespace cxc::gpu_compile;
using lowir::Type;
using lowir::TypeKind;
namespace {
struct Fixture {
    NativeProgramCallerAbiSeal seal;
    Function mir;
    Fixture(){
        seal.error=nullptr;seal.count=8;seal.caller=29;
        mir.symbol=29;mir.record_abi_calls=true;mir.return_type=Type::scalar(TypeKind::I32);
        mir.return_part_count=1;mir.return_parts[0]={RAX,0,TypeKind::I32};
        for(unsigned i=0;i<8;++i) {
            auto& s=seal.sites[i];s.slot=i/2;s.provider=i%2==0;s.callee=s.provider?17+i/2:27;s.call=4+2*i;
            s.address=i;s.signature=s.provider?1:2;
            s.result=s.provider?lowir::kNoId:10+i;
            const auto mask=reg_bit(RDI)|(s.provider?reg_bit(RSI):0);
            mir.abi_calls.push_back({s.callee,s.provider?TypeKind::Void:TypeKind::U8,s.provider?kNoReg:RAX,
                uint8_t(s.provider?0:1),mask,0,s.call});
            Inst inst{};inst.op=Op::Call;inst.type=TypeKind::Void;inst.nops=1;inst.ops[0]=Operand::make_symbol(s.callee);
            inst.aux=mask;mir.insts.push_back(inst);
        }
        Block b{};b.first=0;b.count=8;mir.blocks.push_back(b);
    }
    NativeProgramSelectedAbiObservation run(){return observe_native_program_caller_abi(seal,mir);}
};
template<class M>void reject(M m){Fixture f;m(f);assert(!f.run().observed());}
}
int main(){
    Fixture f;auto r=f.run();assert(r.observed()&&r.calls==8&&r.provider_calls==4&&r.tag_calls==4&&r.register_arguments==12&&r.stack_bytes==0);
    std::swap(f.seal.sites[0],f.seal.sites[7]);assert(f.run().observed());
    reject([](auto& f){f.seal.error="missing";});
    reject([](auto& f){f.mir.symbol=30;});
    reject([](auto& f){f.mir.record_abi_calls=false;});
    reject([](auto& f){f.mir.return_part_count=0;});
    reject([](auto& f){f.mir.return_parts[0].reg=RDI;});
    reject([](auto& f){f.mir.abi_calls.pop_back();});
    reject([](auto& f){f.mir.abi_calls[0].lowir_instruction=99;});
    reject([](auto& f){f.mir.abi_calls[0].lowir_instruction=f.mir.abi_calls[1].lowir_instruction;});
    reject([](auto& f){f.mir.abi_calls[0].symbol=27;});
    reject([](auto& f){f.mir.abi_calls[0].argument_mask=reg_bit(RDI);});
    reject([](auto& f){f.mir.abi_calls[0].stack_bytes=8;});
    reject([](auto& f){f.mir.abi_calls[1].return_part_count=0;});
    reject([](auto& f){f.mir.abi_calls[1].return_type=TypeKind::I64;});
    reject([](auto& f){f.mir.abi_calls[1].return_register=RSI;});
    reject([](auto& f){f.mir.insts[0].aux=0;});
    reject([](auto& f){f.mir.insts[0].aux2=8;});
    reject([](auto& f){f.mir.insts[0].op=Op::TailJump;});
    reject([](auto& f){f.mir.insts[0].ops[0]=Operand::make_symbol(27);});
    reject([](auto& f){f.mir.blocks[0].count=7;});
    std::cout<<"selected caller ABI 2 shapes + 19 mutations\n";
}
