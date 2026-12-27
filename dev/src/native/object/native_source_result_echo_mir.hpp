// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "native/mir/mir.h"
namespace native {
// Exact independent MIR predicate for the already source-sealed O0
// provider leaf: one private home preserves the actual original RDI.
// Physical independent byte decoding remains mandatory.
inline const char* check_native_source_result_echo_mir(const Function& mir) {
    using lowir::TypeKind;
    const auto frame=[](const Operand& o){return o.kind==OperandKind::Mem&&o.reg==kFrame&&
        o.index==kNoReg&&o.scale==1&&o.symbol==lowir::kNoId&&o.disp==-8;};
    const auto reg=[](const Operand& o,Reg r){return o.kind==OperandKind::Reg&&o.reg==r;};
    if(mir.stack_size!=16||mir.omit_frame_pointer||mir.preserve_mask||mir.preserve_offset||
       mir.blocks.size()!=1||mir.blocks[0].first||mir.blocks[0].count!=mir.insts.size()||
       mir.insts.size()<3)return "entry ABI saved destination frame";
    const auto& save=mir.insts.front();const auto& load=mir.insts[mir.insts.size()-2];
    const auto& ret=mir.insts.back();
    if(save.op!=Op::Store||save.type!=TypeKind::Ptr||save.nops!=2||
       !frame(save.ops[0])||!reg(save.ops[1],RDI)||
       load.op!=Op::Load||load.type!=TypeKind::Ptr||load.nops!=2||
       !reg(load.ops[0],RAX)||!frame(load.ops[1])||
       ret.op!=Op::Ret||ret.type!=TypeKind::Void||ret.nops!=1||!reg(ret.ops[0],RAX)||ret.flags)
        return "entry ABI saved destination identity";
    for(unsigned j=0;j<mir.insts.size();++j) {
        const auto& i=mir.insts[j];
        if(i.nops>3)return "entry ABI destination operand extent";
        for(unsigned k=0;k<i.nops;++k) {
            const auto& o=i.ops[k];
            if(o.kind==OperandKind::Mem&&(o.reg==kFrame||o.index==kFrame||o.reg==RBP||o.index==RBP||
               o.reg==RSP||o.index==RSP)&&!((j==0&&k==0)||(j+2==mir.insts.size()&&k==1)))
                return "entry ABI extra destination home use";
        }
    }
    return nullptr;
}
}
