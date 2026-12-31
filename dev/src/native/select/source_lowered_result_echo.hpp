// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "native/select/call_abi.h"
namespace native {
// A source-lowered class MEMORY result is a semantic void return plus
// an actual exclusive hidden first parameter. Its physical SysV result
// still echoes the original caller destination address in RAX.
enum class SourceLoweredResultEcho { not_applicable, required, invalid };
inline SourceLoweredResultEcho source_lowered_result_echo(
        target_model::Target target,bool i386,lowir::Type pointer,
        const lowir::Signature& sig,const lowir::Parameter* params,const CallLayout& layout) {
    using R=SourceLoweredResultEcho;
    if(target!=target_model::Target::Linux||i386||pointer!=lowir::Type::pointer(8)||
       !sig.parameter_count||!params||params[0].pass!=ir_model::PPM_INDIRECT_RESULT)
        return R::not_applicable;
    const auto& p=params[0];
    if(!sig.result.is_void()||p.type!=pointer||p.alias!=ir_model::PALM_EXCLUSIVE_RESULT||
       !p.object_bytes||p.classes||p.shape!=ir_model::AggregateShape{}||p.shape.reserved||
       layout.sret||layout.result!=ArgClass::None||layout.result_parts||
       layout.args.size()!=sig.parameter_count)return R::invalid;
    for(unsigned i=1;i<sig.parameter_count;++i)
        if(params[i].pass==ir_model::PPM_INDIRECT_RESULT)return R::invalid;
    const auto& a=layout.args[0];
    if(a.cls!=ArgClass::Gpr||a.part_count!=1||a.first_part>=layout.parts.size())return R::invalid;
    const auto& part=layout.parts[a.first_part];
    if(part.reg!=RDI||part.stack||part.offset||part.size!=8)return R::invalid;
    return R::required;
}
}
