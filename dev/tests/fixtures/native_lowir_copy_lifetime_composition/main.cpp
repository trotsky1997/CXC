#include "gpu_compile/lowir_copy_lifetime_effect.hpp"
#include "gpu_compile/lowir_local_address.hpp"
#include <cassert>
#include <limits>

using namespace lowir;
using namespace cxc::gpu_compile;

static void range_controls()
{
    LowirCopyLocalRange a,b;
    a.bytes=8;b.bytes=8;
    auto result=match_lowir_copy_local_ranges(a,b);
    assert(!result.same_slot.has_value() && !result.same_range.has_value());
    a.slot=0;b.slot=1;
    result=match_lowir_copy_local_ranges(a,b);
    assert(result.same_slot.has_value() && !*result.same_slot);
    assert(result.same_range.has_value() && !*result.same_range);
    b.slot=0;a.offset=0;
    result=match_lowir_copy_local_ranges(a,b);
    assert(result.same_slot.has_value() && *result.same_slot && !result.same_range.has_value());
    b.offset=0;
    result=match_lowir_copy_local_ranges(a,b);
    assert(result.same_range.has_value() && *result.same_range);
    b.offset=4;
    result=match_lowir_copy_local_ranges(a,b);
    assert(result.same_range.has_value() && !*result.same_range);
    b.offset=0;b.bytes.reset();
    assert(!match_lowir_copy_local_ranges(a,b).same_range.has_value());
    b.bytes=4;
    result=match_lowir_copy_local_ranges(a,b);
    assert(result.same_range.has_value() && !*result.same_range);
    a.offset=std::numeric_limits<uint64_t>::max();a.bytes=std::numeric_limits<uint64_t>::max();
    result=match_lowir_copy_local_ranges(a,a);
    assert(result.same_range.has_value() && *result.same_range);
}

struct Fixture {
    Program program;
    FunctionBody body;
    LowirPointerOrigins origins; // supplied actual origin records, no solver claim
    Fixture() {
        const auto file=program.names.intern("fixture",7);
        body.locations.push_back({file,11,7,3});
        Slot src{};src.type=Type::object(16,3);src.name=program.names.intern("src",3);
        Slot dst{};dst.type=Type::object(16,3);dst.name=program.names.intern("dst",3);
        body.slots.push_back(src);body.slots.push_back(dst);
        Block block{};block.first=block.last=kNoId;block.kind=BlockKind::Plain;
        body.blocks.push_back(block);body.layout.push_back(0);
    }
    TempId temp(Type type) {
        Temp t{};t.type=type;t.def=kNoId;t.kind=TempKind::Plain;
        body.temps.push_back(t);
        return static_cast<TempId>(body.temps.size()-1);
    }
    Value literal(int64_t value) {
        const auto id=static_cast<uint32_t>(body.literals.size());
        body.literals.push_back({static_cast<uint64_t>(value),value<0?UINT64_MAX:uint64_t{0}});
        return Value::make(ValueKind::Integer,id);
    }
    InstId emit(Opcode op, Type type, TempId result=kNoId, Value a=Value::none(),
                Value b=Value::none(), int64_t immediate=0, bool placed=true) {
        Instruction inst{};inst.op=op;inst.type=type;inst.result=result;inst.next=kNoId;
        inst.order=MemoryOrder::Relaxed;inst.location=1;
        inst.ops[0]=a;inst.ops[1]=b;inst.ops[2]=Value::none();inst.immediate=immediate;
        const auto id=static_cast<InstId>(body.instructions.size());
        body.instructions.push_back(inst);
        if (placed) {
            auto& block=body.blocks[0];
            if (block.first==kNoId) block.first=id;
            else body.instructions[block.last].next=id;
            block.last=id;
        }
        if(result!=kNoId)body.temps[result].def=id;
        return id;
    }
    void slot_origin(TempId temp) {
        LowirPointerOriginRow row;row.temp=temp;row.origins.push_back({PointerOriginKind::slot,1});
        origins.rows.push_back(row);
    }
};

int main()
{
    range_controls();
    Fixture f;
    const auto ptr=f.body.pointer_type(), v=Type::scalar(TypeKind::Void), byte=Type::scalar(TypeKind::I8);
    const auto dynamic_index=f.temp(Type::scalar(TypeKind::I64));
    f.body.parameter_count=1;
    const auto base=f.temp(ptr);f.emit(Opcode::Addr,ptr,base,Value::slot(1));f.slot_origin(base);
    const auto field=f.temp(ptr);f.emit(Opcode::Index,byte,field,Value::temp(base),f.literal(4));f.slot_origin(field);
    const auto beyond=f.temp(ptr);f.emit(Opcode::Index,byte,beyond,Value::temp(base),f.literal(20));f.slot_origin(beyond);
    const auto negative=f.temp(ptr);f.emit(Opcode::Index,byte,negative,Value::temp(base),f.literal(-1));f.slot_origin(negative);
    const auto dynamic=f.temp(ptr);f.emit(Opcode::Index,byte,dynamic,Value::temp(base),Value::temp(dynamic_index));f.slot_origin(dynamic);
    const auto zero=f.emit(Opcode::ZeroInit,v,kNoId,Value::slot(1),Value::none(),16);
    const auto copy=f.emit(Opcode::CopyObject,v,kNoId,Value::slot(0),Value::temp(field),4);
    const auto same=f.emit(Opcode::CopyObject,v,kNoId,Value::slot(0),Value::slot(0),8);
    const auto out=f.emit(Opcode::CopyObject,v,kNoId,Value::slot(0),Value::temp(beyond),4);
    const auto neg=f.emit(Opcode::CopyObject,v,kNoId,Value::slot(0),Value::temp(negative),4);
    const auto dyn=f.emit(Opcode::CopyObject,v,kNoId,Value::slot(0),Value::temp(dynamic),4);
    const auto unknown=f.emit(Opcode::CopyObject,v,kNoId,Value::slot(0),Value::slot(0),-1);
    const auto checkpoint=f.temp(ptr), address=f.temp(ptr);
    f.emit(Opcode::StackSave,ptr,checkpoint);
    const auto allocation=f.emit(Opcode::StackAlloc,ptr,address);
    const auto restore=f.emit(Opcode::StackRestore,v,kNoId,Value::temp(checkpoint));
    const auto load=f.emit(Opcode::Load,Type::scalar(TypeKind::I64),kNoId,Value::temp(address));
    f.emit(Opcode::Return,v);
    const auto unplaced=f.emit(Opcode::CopyObject,v,kNoId,Value::slot(0),Value::slot(1),8,false);

    SlotId slot=kNoId;int64_t offset=0;
    assert(decode_local_slot_address(f.body,Value::temp(field),slot,offset)&&slot==1&&offset==4);
    assert(decode_local_slot_address(f.body,Value::temp(beyond),slot,offset)&&offset==20);
    assert(decode_local_slot_address(f.body,Value::temp(negative),slot,offset)&&offset==-1);
    assert(!decode_local_slot_address(f.body,Value::temp(dynamic),slot,offset));
    const auto local=collect_local_instruction_facts(f.program,f.body,f.origins);
    assert(local.accesses.size()==1 && local.accesses[0].instruction==load && !local.accesses[0].known_slot_base);
    const auto facts=lowir_memory_copy_facts(f.body,f.origins);
    assert(facts.size()==8 && facts[1].instruction==copy&&facts[1].overlap==CopyOverlap::disjoint);
    assert(facts[2].instruction==same&&facts[2].overlap==CopyOverlap::identical);
    assert(!facts[6].extent_known&&facts[7].instruction==unplaced);
    const auto init=observe_lowir_memory_initialization_copies(f.program,f.body,f.origins,local);
    assert(init.size()==3&&init[0].instruction==zero&&init[0].complete_slot);
    assert(init[1].instruction==copy&&init[1].byte_offset==4&&init[1].bytes==4&&init[1].partial_write);
    assert(init[2].instruction==same&&init[2].partial_write&&init[2].bytes==8);
    const auto epochs=lowir_stack_epoch_accesses(f.body);
    assert(epochs.size()==1&&epochs[0].instruction==load&&epochs[0].allocation==allocation&&epochs[0].restore==restore);
    const auto rows=observe_lowir_copy_lifetime_effects(f.program,f.body,f.origins,local);
    const InstId expected[]={zero,copy,same,out,neg,dyn,unknown,unplaced};
    assert(rows.size()==8);
    for(size_t i=0;i<8;++i) {
        const auto& r=rows[i];assert(r.instruction==expected[i]&&r.location.line==11&&r.location.scope==3);
        // Epochs are Load/Store findings; CopyObject/ZeroInit use distinct IDs.
        assert(r.stack_epoch_accesses.empty());
        assert(r.initialization_present==(i<3));
        if(i<3)assert(r.initialization.instruction==expected[i]);
    }
    assert(rows[0].zero_init&&rows[0].initialization.complete_slot&&!rows[0].origin_match.same_slot.has_value());
    assert(rows[1].destination_range.slot==1&&*rows[1].destination_range.offset==4&&*rows[1].destination_range.bytes==4);
    assert(rows[1].origin_match.same_slot.has_value()&&!*rows[1].origin_match.same_slot);
    assert(rows[2].origin_match.same_slot.has_value()&&*rows[2].origin_match.same_slot&&*rows[2].origin_match.same_range);
    for(size_t i=3;i<6;++i)assert(rows[i].destination_range.slot==1&&!rows[i].destination_range.offset.has_value());
    assert(!rows[6].destination_range.bytes.has_value()&&!rows[6].origin_match.same_range.has_value());
    assert(rows[7].destination_range.slot==1&&*rows[7].destination_range.offset==0&&!rows[7].initialization_present);
    auto uncertain=f.origins;
    for(auto& origin:uncertain.rows)if(origin.temp==field)origin.unknown=true;
    const auto changed=observe_lowir_copy_lifetime_effects(f.program,f.body,uncertain,local);
    assert(changed.size()==8&&!changed[1].initialization_present&&changed[1].destination_range.slot==kNoId);
    assert(!changed[1].origin_match.same_slot.has_value()&&changed[0].initialization_present);
    return 42;
}
