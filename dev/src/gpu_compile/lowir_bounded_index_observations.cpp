#include "lowir_bounded_index_observations.hpp"
#include <limits>
namespace cxc { namespace gpu_compile {
namespace {
bool sum(std::int64_t a,std::int64_t b,std::int64_t& out) {
    if((b>0&&a>INT64_MAX-b)||(b<0&&a<INT64_MIN-b))return false;
    out=a+b;return true;
}
bool multiply(std::int64_t n,std::uint64_t width,std::int64_t& out){
    if(!width||width>static_cast<std::uint64_t>(INT64_MAX))return false;
    const auto scale=static_cast<std::int64_t>(width);
    if(n>INT64_MAX/scale||n<INT64_MIN/scale)return false;
    out=n*scale;return true;
}
bool literal(const lowir::FunctionBody& body,lowir::Value value,std::int64_t& out) {
    if(!value.is(lowir::ValueKind::Integer)||value.index>=body.literals.size())return false;
    const auto& bits=body.literals[value.index];
    if(bits.low<=static_cast<std::uint64_t>(INT64_MAX))out=static_cast<std::int64_t>(bits.low);
    else out=-1-static_cast<std::int64_t>(UINT64_MAX-bits.low);
    return bits.high==(out<0?UINT64_MAX:0);
}
struct Base {lowir::SlotId slot=lowir::kNoId;std::int64_t offset=0;};
bool base_for(const lowir::FunctionBody& body,lowir::Value value,Base& out,std::size_t remaining){
    using O=lowir::Opcode;using K=lowir::ValueKind;
    if(!remaining)return false;
    if(value.is(K::Slot)&&value.index<body.slots.size()) {out={value.index,0};return true;}
    if(!value.is(K::Temp)||value.index>=body.temps.size())return false;
    const auto id=body.temps[value.index].def;
    if(id>=body.instructions.size()) return false;
    const auto& inst=body.instructions[id];
    if(inst.op==O::Addr && inst.ops[0].is(K::Slot)&&inst.ops[0].index<body.slots.size()){
        out={inst.ops[0].index,0};return true;
    }
    if(inst.op==O::Copy)return base_for(body,inst.ops[0],out,remaining-1);
    if(inst.op!=O::Index || !base_for(body,inst.ops[0],out,remaining-1)) return false;
    std::int64_t index,bytes;
    return literal(body,inst.ops[1],index)&&multiply(index,lowir::storage_bytes(inst.type),bytes)&&sum(out.offset,bytes,out.offset);
}
}
std::vector<LowirIndexRange> lowir_index_ranges(const lowir::Program& program,const lowir::FunctionBody& body,const LowirSignedRanges& signed_ranges) {
    std::vector<LowirIndexRange> result;
    for(auto block:body.layout){
        if(block>=body.blocks.size())continue;
        for(auto id=body.blocks[block].first;id!=lowir::kNoId&&id<body.instructions.size();id=body.instructions[id].next){
            const auto& inst=body.instructions[id];
            if(inst.op==lowir::Opcode::Index) {
                LowirIndexRange row;row.instruction=id;row.location=body.location_of(inst);
                if(row.location.file&&row.location.file<program.names.size())row.source_file=program.spelling(row.location.file);
                Base base;
                if(base_for(body,inst.ops[0],base,body.temps.size()+1)){
                    row.slot=base.slot;row.slot_bytes=lowir::storage_bytes(body.slots[base.slot].type);
                    std::int64_t lo=0,hi=0;
                    bool known=literal(body,inst.ops[1],lo);
                    if(known)hi=lo;
                    else if(inst.ops[1].is(lowir::ValueKind::Temp)&&signed_ranges.converged&&inst.ops[1].index<signed_ranges.temps.size()){
                        const auto& range=signed_ranges.temps[inst.ops[1].index];
                        known=range.known;lo=range.minimum;hi=range.maximum;
                    }
                    std::int64_t low_bytes,high_bytes;
                    const auto width=lowir::storage_bytes(inst.type);
                    if(row.slot_bytes&&known&&multiply(lo,width,low_bytes)&&multiply(hi,width,high_bytes)&&
                       sum(base.offset,low_bytes,row.minimum_offset)&&sum(base.offset,high_bytes,row.maximum_offset)){
                        const auto upper_inside=row.maximum_offset>=0&&static_cast<std::uint64_t>(row.maximum_offset)<=row.slot_bytes;
                        const auto lower_inside=row.minimum_offset>=0&&static_cast<std::uint64_t>(row.minimum_offset)<=row.slot_bytes;
                        if(lower_inside&&upper_inside)row.status=IndexRangeStatus::within_or_one_past;
                        else if(row.maximum_offset<0||(row.minimum_offset>=0&&static_cast<std::uint64_t>(row.minimum_offset)>row.slot_bytes))
                            row.status=IndexRangeStatus::outside;
                        else row.status=IndexRangeStatus::may_outside;
                    }
                }
                result.push_back(std::move(row));
            }
            if(id==body.blocks[block].last)break;
        }
    }
    return result;
}
} }
