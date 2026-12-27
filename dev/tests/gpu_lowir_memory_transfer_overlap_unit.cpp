#include "gpu_compile/lowir_memory_transfer_overlap.hpp"

#include <cassert>
#include <cstdint>
#include <limits>

using namespace cxc::gpu_compile;

namespace {
using Relation = LowirTransferOverlap;

LowirTransferRange range(lowir::SlotId slot, std::int64_t offset, std::uint64_t bytes) {
    return {slot, offset, bytes};
}

void test_transfer_ranges() {
    const auto a = range(1, 4, 8);
    auto r = classify_lowir_transfer_overlap(a, a);
    assert(r.same_slot && r.relation == Relation::same_range);
    r = classify_lowir_transfer_overlap(a, range(2, 4, 8));
    assert(!r.same_slot && r.relation == Relation::disjoint);
    r = classify_lowir_transfer_overlap(a, range(1, 12, 3));
    assert(r.same_slot && r.relation == Relation::disjoint);
    assert(classify_lowir_transfer_overlap(a, range(1, 11, 3)).relation == Relation::potential_overlap);
    assert(classify_lowir_transfer_overlap(range(1, 11, 3), a).relation == Relation::potential_overlap);
    assert(classify_lowir_transfer_overlap(a, range(1, 4, 2)).relation == Relation::potential_overlap);
    assert(classify_lowir_transfer_overlap(a, range(1, 6, 0)).relation == Relation::disjoint);
}

void test_missing_facts() {
    const auto a = range(1, 0, 4);
    auto r = classify_lowir_transfer_overlap(a, {1, std::nullopt, 4});
    assert(r.same_slot && r.relation == Relation::unknown);
    r = classify_lowir_transfer_overlap(a, {1, 0, std::nullopt});
    assert(r.same_slot && r.relation == Relation::unknown);
    r = classify_lowir_transfer_overlap(a, {});
    assert(!r.same_slot && r.relation == Relation::unknown);
    assert(classify_lowir_transfer_overlap({}, {}).relation == Relation::unknown);
}

void test_extreme_offsets() {
    const auto lo = (std::numeric_limits<std::int64_t>::min)();
    const auto hi = (std::numeric_limits<std::int64_t>::max)();
    const auto width = (std::numeric_limits<std::uint64_t>::max)();
    assert(classify_lowir_transfer_overlap(range(1, lo, width), range(1, hi, 1)).relation == Relation::disjoint);
    assert(classify_lowir_transfer_overlap(range(1, hi, 2), range(1, hi - 1, 2)).relation == Relation::potential_overlap);
    assert(classify_lowir_transfer_overlap(range(1, -4, 8), range(1, 0, 4)).relation == Relation::potential_overlap);
}
void test_observed_transfers() {
    using namespace lowir;
    FunctionBody body;
    Slot slot{};slot.type=Type::object(16,3);
    body.slots.push_back(slot);body.slots.push_back(slot);
    Block block{};block.first=block.last=kNoId;block.kind=BlockKind::Plain;
    body.blocks.push_back(block);body.layout.push_back(0);
    const auto ptr=body.pointer_type(), byte=Type::scalar(TypeKind::I8), v=Type::scalar(TypeKind::Void);
    auto temp=[&](Type type) {
        Temp t{};t.type=type;t.def=kNoId;t.kind=TempKind::Plain;
        body.temps.push_back(t);return static_cast<TempId>(body.temps.size()-1);
    };
    auto literal=[&](int64_t value) {
        const auto id=static_cast<uint32_t>(body.literals.size());
        body.literals.push_back({static_cast<uint64_t>(value),value<0?UINT64_MAX:uint64_t{0}});
        return Value::make(ValueKind::Integer,id);
    };
    auto emit=[&](Opcode op,Type type,TempId result,Value a,Value b,int64_t bytes) {
        Instruction inst{};inst.op=op;inst.type=type;inst.order=MemoryOrder::Relaxed;
        inst.result=result;inst.next=kNoId;inst.ops[0]=a;inst.ops[1]=b;inst.ops[2]=Value::none();
        inst.immediate=bytes;
        const auto id=static_cast<InstId>(body.instructions.size());
        body.instructions.push_back(inst);
        auto& placed=body.blocks[0];
        if(placed.first==kNoId)placed.first=id;
        else body.instructions[placed.last].next=id;
        placed.last=id;
        if(result!=kNoId)body.temps[result].def=id;
        return id;
    };
    LowirPointerOrigins origins; // supplied real advisory origin records
    auto origin=[&](TempId id) {
        LowirPointerOriginRow row;row.temp=id;row.origins.push_back({PointerOriginKind::slot,0});
        origins.rows.push_back(row);
    };
    const auto dynamic_index=temp(Type::scalar(TypeKind::I64));body.parameter_count=1;
    const auto base=temp(ptr);
    emit(Opcode::Addr,ptr,base,Value::slot(0),Value::none(),0);origin(base);
    auto index=[&](Value offset) {
        const auto id=temp(ptr);
        emit(Opcode::Index,byte,id,Value::temp(base),offset,0);origin(id);return id;
    };
    const auto adjacent=index(literal(8)),overlap=index(literal(4)),beyond=index(literal(20)),
               negative=index(literal(-1)),dynamic=index(Value::temp(dynamic_index));
    const auto direct=Value::slot(0);
    const auto same=emit(Opcode::CopyObject,v,kNoId,direct,direct,8);
    const auto disjoint=emit(Opcode::CopyObject,v,kNoId,direct,Value::slot(1),8);
    const auto edge=emit(Opcode::CopyObject,v,kNoId,direct,Value::temp(adjacent),8);
    const auto partial=emit(Opcode::CopyObject,v,kNoId,direct,Value::temp(overlap),8);
    const auto reversed=emit(Opcode::CopyObject,v,kNoId,Value::temp(overlap),direct,8);
    const auto empty=emit(Opcode::CopyObject,v,kNoId,direct,Value::temp(overlap),0);
    const auto out=emit(Opcode::CopyObject,v,kNoId,direct,Value::temp(beyond),4);
    const auto neg=emit(Opcode::CopyObject,v,kNoId,direct,Value::temp(negative),4);
    const auto dyn=emit(Opcode::CopyObject,v,kNoId,direct,Value::temp(dynamic),4);
    const auto unknown=emit(Opcode::CopyObject,v,kNoId,direct,direct,-1);
    emit(Opcode::ZeroInit,v,kNoId,direct,Value::none(),16);
    emit(Opcode::Return,v,kNoId,Value::none(),Value::none(),0);
    const auto rows=observe_lowir_memory_transfer_overlaps(body,origins);
    const InstId ids[]={same,disjoint,edge,partial,reversed,empty,out,neg,dyn,unknown};
    const Relation relations[]={Relation::same_range,Relation::disjoint,Relation::disjoint,
        Relation::potential_overlap,Relation::potential_overlap,Relation::disjoint,
        Relation::unknown,Relation::unknown,Relation::unknown,Relation::unknown};
    assert(rows.size()==10);
    for(size_t i=0;i<10;++i) {
        assert(rows[i].instruction==ids[i]&&rows[i].policy==LowirTransferPolicy::copy);
        assert(rows[i].overlap.relation==relations[i]&&rows[i].overlap.same_slot==(i!=1));
    }
    assert(rows[2].destination.offset.has_value()&&*rows[2].destination.offset==8&&*rows[2].destination.bytes==8);
    assert(rows[3].destination.offset.has_value()&&*rows[3].destination.offset==4);
    assert(rows[4].source.offset.has_value()&&*rows[4].source.offset==4);
    assert(rows[5].destination.bytes.has_value()&&*rows[5].destination.bytes==0);
    for(size_t i=6;i<9;++i)assert(rows[i].destination.slot==0&&!rows[i].destination.offset.has_value());
    assert(!rows[9].source.bytes.has_value()&&!rows[9].destination.bytes.has_value());
    for(auto& row:origins.rows)if(row.temp==overlap)row.unknown=true;
    const auto uncertain=observe_lowir_memory_transfer_overlaps(body,origins);
    assert(uncertain.size()==10&&uncertain[3].destination.slot==kNoId);
    assert(uncertain[3].overlap.relation==Relation::unknown&&!uncertain[3].overlap.same_slot);
    assert(uncertain[4].source.slot==kNoId&&uncertain[4].overlap.relation==Relation::unknown);
}
} // namespace

int main() {
    test_transfer_ranges();
    test_missing_facts();
    test_extreme_offsets();
    test_observed_transfers();
}
