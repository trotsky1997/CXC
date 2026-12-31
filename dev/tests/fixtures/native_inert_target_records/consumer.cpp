// SPDX-License-Identifier: Apache-2.0
#include "target_model.h"
using namespace target_model;
CxxAbi observed_abi(Target);
DataLayout observed_layout(Target);
OptimizationModel observed_costs(Target);
static_assert(sizeof(CxxAbi)==5&&alignof(CxxAbi)==1);
static_assert(sizeof(DataLayout)==6&&alignof(DataLayout)==1);
static_assert(sizeof(OptimizationModel)==6&&alignof(OptimizationModel)==1);
int main() {
    // The wrappers are in a different real TU: runtime target arguments,
    // actual by-value aggregate return, actual field reads. Ordinary only.
    CxxAbi l=observed_abi(Target::Linux),a=observed_abi(Target::AArch64Linux),w=observed_abi(Target::Wasm32);
    if(l.word_bytes!=8||l.member_function_tag!=MemberFunctionTag::Function||l.indirect_member_function||l.structor_returns_this||l.guard_bytes!=8)return 1;
    if(a.word_bytes!=8||a.member_function_tag!=MemberFunctionTag::Adjustment||a.indirect_member_function||a.structor_returns_this||a.guard_bytes!=8)return 2;
    if(w.word_bytes!=4||w.member_function_tag!=MemberFunctionTag::Adjustment||!w.indirect_member_function||!w.structor_returns_this||w.guard_bytes!=4)return 3;
    DataLayout dl=observed_layout(Target::Linux),da=observed_layout(Target::AArch64Linux),dw=observed_layout(Target::Wasm32);
    if(dl.pointer_bytes!=8||dl.long_bytes!=8||dl.long_double_bytes!=16||dl.long_double_alignment!=16||dl.long_double_format!=ExtendedFloat::X87||dl.byte_order!=ByteOrder::Little)return 4;
    if(da.pointer_bytes!=8||da.long_bytes!=8||da.long_double_bytes!=16||da.long_double_alignment!=16||da.long_double_format!=ExtendedFloat::Binary128||da.byte_order!=ByteOrder::Little)return 5;
    if(dw.pointer_bytes!=4||dw.long_bytes!=4||dw.long_double_bytes!=16||dw.long_double_alignment!=16||dw.long_double_format!=ExtendedFloat::Binary128||dw.byte_order!=ByteOrder::Little)return 6;
    OptimizationModel ol=observed_costs(Target::Linux),oa=observed_costs(Target::AArch64Linux),ow=observed_costs(Target::Wasm32);
    if(!ol.scaled_memory_operands||ol.locals_survive_calls||!ol.floating_literal_loads||ol.packed_i32_multiply||ol.floating_registers!=16||!ol.pairs_float_stores)return 7;
    if(!oa.scaled_memory_operands||oa.locals_survive_calls||oa.floating_literal_loads||!oa.packed_i32_multiply||oa.floating_registers!=32||oa.pairs_float_stores)return 8;
    if(ow.scaled_memory_operands||!ow.locals_survive_calls||ow.floating_literal_loads||!ow.packed_i32_multiply||ow.floating_registers!=16||ow.pairs_float_stores)return 9;
    return 42;
}
