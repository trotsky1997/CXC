#include "lowir_local_facts.hpp"
#include "lowir_local_address.hpp"
#include <limits>

namespace cxc { namespace gpu_compile {
namespace {
using lowir::Opcode;
using lowir::ValueKind;
struct Address {
    lowir::SlotId slot=lowir::kNoId;
    std::int64_t offset=0;
};
bool add_offset(std::int64_t base,std::int64_t delta,std::int64_t& out) {
    if ((delta>0 && base>INT64_MAX-delta) || (delta<0 && base<INT64_MIN-delta)) return false;
    out=base+delta; return true;
}
bool literal_offset(const lowir::FunctionBody& body, lowir::Value value,std::int64_t& offset) {
    if(!value.is(ValueKind::Integer) || value.index>=body.literals.size()) return false;
    const auto l=body.literals[value.index];
    if(l.high!=0 && l.high!=UINT64_MAX) return false;
    offset=static_cast<std::int64_t>(l.low);
    return l.high==(offset<0?UINT64_MAX:0);
}
bool address_of(const lowir::FunctionBody& body,lowir::Value address,Address& out,std::size_t budget) {
    if (!budget || !address.is(ValueKind::Temp) || address.index>=body.temps.size()) return false;
    const auto def=body.temps[address.index].def;
    if(def>=body.instructions.size()) return false;
    const auto& inst=body.instructions[def];
    if(inst.op==Opcode::Addr && inst.ops[0].is(ValueKind::Slot) && inst.ops[0].index<body.slots.size()) {
        out.slot=inst.ops[0].index; out.offset=0; return true;
    }
    if(inst.op==Opcode::Copy) return address_of(body,inst.ops[0],out,budget-1);
    if(inst.op!=Opcode::Index || !address_of(body,inst.ops[0],out,budget-1)) return false;
    std::int64_t index=0;
    if(!literal_offset(body,inst.ops[1],index)) return false;
    const auto width=lowir::storage_bytes(inst.type);
    if(!width || width>static_cast<std::uint64_t>(INT64_MAX)) return false;
    const auto scale=static_cast<std::int64_t>(width);
    if(index>INT64_MAX/scale || index<INT64_MIN/scale) return false;
    return add_offset(out.offset,index*scale,out.offset);
}
const LowirPointerOriginRow* origin_of(const LowirPointerOrigins& origins,lowir::TempId id) {
    for(const auto& row:origins.rows) if(row.temp==id) return &row;
    return nullptr;
}
}
bool decode_local_slot_address(const lowir::FunctionBody& body, lowir::Value value,
                               lowir::SlotId& slot, std::int64_t& offset) {
    if (value.is(ValueKind::Slot)) {
        if (value.index >= body.slots.size()) return false;
        slot=value.index; offset=0;
        return true;
    }
    Address decoded;
    if (!address_of(body,value,decoded,body.temps.size()+1)) return false;
    slot=decoded.slot; offset=decoded.offset;
    return true;
}

LocalInstructionFacts collect_local_instruction_facts(const lowir::Program& program,
    const lowir::FunctionBody& body,const LowirPointerOrigins& origins) {
    LocalInstructionFacts result;
    std::vector<bool> seen(body.instructions.size());
    for(auto block:body.layout) {
        if(block>=body.blocks.size()) continue;
        auto id=body.blocks[block].first;
        while(id!=lowir::kNoId && id<body.instructions.size() && !seen[id]) {
            seen[id]=true;
            const auto& inst=body.instructions[id];
            if(inst.op==Opcode::Load || inst.op==Opcode::Store) {
                const auto operand=inst.ops[inst.op==Opcode::Load?0:1];
                LowirMemoryAccessRangeInput access; access.instruction=id;
                access.address_temp=operand.is(ValueKind::Temp)?operand.index:lowir::kNoId;
                access.access=inst.op==Opcode::Load?PointerAccessKind::load:PointerAccessKind::store;
                access.access_width_bytes=lowir::storage_bytes(inst.type);
                access.width_known=access.access_width_bytes!=0;
                Address address;
                if(address_of(body,operand,address,body.temps.size()+1)) {
                    access.known_slot_base=access.offset_known=true;
                    access.slot_id=address.slot; access.byte_offset=address.offset;
                    access.slot_size_bytes=lowir::storage_bytes(body.slots[address.slot].type);
                    access.slot_size_known=true;
                }
                result.accesses.push_back(access);
            }
            if(inst.op==Opcode::Return && inst.ops[0].is(ValueKind::Temp)) {
                const auto temp=inst.ops[0].index;
                const auto* row=origin_of(origins,temp);
                if(row) for(const auto& origin:row->origins)
                    if(origin.kind==PointerOriginKind::slot && origin.id<body.slots.size())
                    {
                        LocalReturnEscape escaped{id,temp,origin.id,!row->unknown&&row->origins.size()==1};
                        escaped.location=body.location_of(inst);
                        if(escaped.location.file&&escaped.location.file<program.names.size())
                            escaped.source_file=program.spelling(escaped.location.file);
                        const auto slot_name=body.slots[origin.id].name;
                        if(slot_name&&slot_name<program.names.size())escaped.slot_name=program.spelling(slot_name);
                        result.return_escapes.push_back(std::move(escaped));
                    }
            }
            bool exception=lowir::is_eh_marker(inst.op) || inst.op==Opcode::Exception ||
                inst.op==Opcode::ExceptionSelector || inst.op==Opcode::Throw || inst.op==Opcode::Resume;
            if(inst.op==Opcode::Call) {
                LocalCallEffect effect; effect.instruction=id;
                if(inst.ops[0].is(ValueKind::Symbol)) effect.callee=inst.ops[0].index;
                if(const auto* signature=program.call_boundary(inst)) {
                    const auto& boundary=signature->boundary;
                    effect.boundary_known=true;
                    effect.may_read=boundary.effects!=ir_model::CFXM_READNONE;
                    effect.may_write=boundary.effects==ir_model::CFXM_DEFAULT;
                    effect.may_unwind=boundary.unwind!=ir_model::CUM_NO;
                    effect.no_return=boundary.returns==ir_model::CRM_NORETURN;
                }
                exception=effect.may_unwind;
                result.calls.push_back(effect);
            }
            if(exception) result.exception_sites.push_back({id,inst.op,body.location_of(inst)});
            if(id==body.blocks[block].last) break;
            id=inst.next;
        }
    }
    return result;
}
} }
