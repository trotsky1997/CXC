#include "lowir_slot_init_partitions.hpp"
#include "native_strict_pair_lowir.hpp"
#include "native_strict_integral_lowir.hpp"
#include "native_strict_byte_lowir.hpp"
#include "native_strict_string_lowir.hpp"
#include "native_strict_parser_lowir.hpp"
#include "native_strict_parser_forward_lowir.hpp"
#include "lowir_slot_region_lookup.hpp"
#include "lowir_slot_call_observation.hpp"
#include "lowir_slot_tls_type_match.hpp"
#include "lowir_slot_partition_append.hpp"
#include "lowir_slot_init_diagnostic_order.hpp"
#include "lowir_slot_tls_use_count.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace cxc { namespace gpu_compile {
namespace {
using namespace lowir_model;

bool scalar_slot(Type type)
{
    return type.is_integer() || type.is_float() || type.is_pointer();
}

// The local-only initialization graph allows a direct call with numeric
// values, never a local address/pointer/object argument or an indirect
// signature. The surrounding whole-body validation still rejects address
// taking, non-slot memory and exception-handler instructions.
bool numeric_value_call(const lowir::FunctionBody& body, const lowir::Instruction& inst)
{
    if (inst.ops[0].kind != ValueKind::Symbol || inst.flags != 0 ||
        inst.ops[1].kind != ValueKind::None || inst.ops[2].kind != ValueKind::None ||
        (!inst.type.is_void() && !inst.type.is_integer() && !inst.type.is_float()) ||
        (inst.extra_count != 0 && static_cast<std::uint64_t>(inst.extra_first) +
            inst.extra_count > body.operands.size()))
        return false;
    for (std::uint32_t k = 0; k < inst.extra_count; ++k) {
        const auto arg = body.operands[inst.extra_first + k];
        if (arg.kind == ValueKind::Temp) {
            if (arg.index >= body.temps.size() ||
                (!body.temps[arg.index].type.is_integer() && !body.temps[arg.index].type.is_float()))
                return false;
        } else if ((arg.kind != ValueKind::Integer && arg.kind != ValueKind::Float) ||
                   arg.index >= body.literals.size()) {
            return false;
        }
    }
    return true;
}

bool ordinary_op(Opcode op)
{
    switch (op) {
    case Opcode::Const:
    case Opcode::Copy:
    case Opcode::Unary:
    case Opcode::Binary:
    case Opcode::Compare:
    case Opcode::Select:
    case Opcode::Convert:
    case Opcode::Jump:
    case Opcode::Branch:
    case Opcode::Switch:
    case Opcode::Call:
    case Opcode::Return:
    case Opcode::Unreachable:
        return true;
    default:
        return false;
    }
}

struct SlotFact {
    std::size_t partition;
    std::uint64_t bit;
};

// Closed pointer projection for the typed immutable scalar reference
// scope. Identify actual physical instruction ids, never debug names.
// A single immutable slot binding can execute repeatedly in a loop, but
// every such store has the same referent and the CFG validates each read.
// Reject unsupported layouts and uses before exposing any alias projection.
struct ClosedScalarAliases {
    std::vector<uint32_t> tls_access;
    std::size_t tls_addresses=0;
    std::vector<SlotId> read_owner;
    std::vector<SlotId> write_owner;
    std::vector<bool> address;
    InstId empty_zero=kNoId;
    std::vector<uint32_t> field_access;
    std::size_t mixed_nested_projections=0;
    std::vector<bool> borrowed_load;
    std::vector<std::vector<SlotId>> call_reads;
    std::vector<bool> proved_calls;
    std::vector<bool> mutable_bool_store;
    std::vector<bool> parser_output_store;
    std::vector<std::pair<uint32_t,SlotId>> mutable_bool_calls;
    std::size_t mutable_bool_reads=0,mutable_bool_writes=0;
    std::vector<std::pair<uint32_t,SlotId>> array_view_calls;
    std::vector<uint32_t> array_view_read_offsets;
    std::vector<std::vector<uint32_t>> array_view_call_fields;
    std::string unsupported;
    InstId unsupported_inst = kNoId;
};

ClosedScalarAliases prove_closed_scalar_aliases(const lowir::FunctionBody& body, const std::vector<LowirObjectFieldRegion>& regions, uint32_t symbol=kNoId, const LowirBorrowContracts* contracts=nullptr, const LowirMutableAliases* mutable_aliases=nullptr,const LowirTlsRegions* tls=nullptr,const LowirMutableBoolSymbols* mutable_bool=nullptr,const LowirArrayViewSymbols* array_view=nullptr, const LowirEmptyStorage* empty=nullptr)
{
    ClosedScalarAliases out;
    if(tls)out.tls_access.assign(body.instructions.size(),kNoId);
    std::vector<uint32_t> tls_owner(tls?body.temps.size():0,kNoId);
    std::vector<unsigned char> tls_uses(tls?body.temps.size():0,0);
    out.read_owner.assign(body.instructions.size(),kNoId);
    const bool mutable_bool_body=mutable_bool&&mutable_bool->count(symbol);
    const bool array_view_body=array_view&&array_view->count(symbol);
    const Type view_storage=Type::object(4,0),view_element=Type::scalar(TypeKind::U8);
    std::vector<uint32_t> remote_view_cell(array_view_body?body.temps.size():0,kNoId);
    if(array_view)out.array_view_call_fields.resize(body.instructions.size());
    if(mutable_bool_body)out.mutable_bool_store.assign(body.instructions.size(),false);
    const bool has_mutable=mutable_aliases&&!mutable_aliases->empty();
    if(has_mutable)out.write_owner.assign(body.instructions.size(),kNoId);
    std::vector<SlotId> mutable_origin(has_mutable?body.temps.size():0,kNoId);
    out.address.assign(body.instructions.size(),false);
    out.borrowed_load.assign(body.instructions.size(),false);
    out.call_reads.resize(body.instructions.size());
    out.proved_calls.assign(body.instructions.size(),false);
    std::vector<Type> remote(body.temps.size(),Type::scalar(TypeKind::Void));
    std::vector<Type> remote_slot(body.slots.size(),Type::scalar(TypeKind::Void));
    if(contracts) {
        auto c=contracts->find(symbol);
        if(c==contracts->end()||c->second.size()!=body.parameter_count||body.parameter_count>body.temps.size()) {
            out.unsupported="missing actual typed borrow signature";return out;
        }
        if(mutable_bool_body&&(c->second.size()!=1||c->second[0]!=Type::scalar(TypeKind::U8))) {
            out.unsupported="mutable bool body lacks exact one-byte referent signature";return out;
        }
        if(array_view_body&&(c->second.size()!=2||c->second[0]!=view_storage||!c->second[1].is_void())) {
            out.unsupported="readonly byte view body lacks exact four-byte referent signature";return out;
        }
        for(uint32_t i=0;i<body.parameter_count;++i) {
            const auto t=c->second[i];
            if(t.is_void()!=!body.temps[i].type.is_pointer()) {out.unsupported="borrow parameter disagrees with actual LowIR";return out;}
            if(!t.is_void())remote[i]=t;
        }
    }
    std::vector<SlotId> temp_owner(body.temps.size(),kNoId);
    std::vector<SlotId> binding(body.slots.size(),kNoId);
    std::vector<SlotId> root(body.temps.size(),kNoId);
    std::vector<uint32_t> field(body.temps.size(),kNoId);
    const bool has_nested=std::any_of(regions.begin(),regions.end(),[](const auto& r){return r.mixed_nested;});
    std::vector<SlotId> nested_parent(has_nested?body.temps.size():0,kNoId);
    std::vector<uint32_t> nested_uses(has_nested?body.temps.size():0,0);
    std::vector<bool> nested_slot(has_nested?body.slots.size():0,false);
    std::vector<bool> object(body.slots.size(),false);
    std::vector<uint32_t> first_array(body.slots.size(),kNoId);
    out.field_access.assign(body.instructions.size(),kNoId);
    std::vector<InstId> active;
    std::vector<bool> seen(body.instructions.size(),false);
    auto fail = [&](InstId id,const char* message) {
        out.unsupported = message; out.unsupported_inst = id;
        return std::move(out);
    };
    // Validate the complete physical region table before relying on any
    // source projection. Regions are fixed, disjoint scalar storage.
    SlotId prior=kNoId;
    uint64_t end=0;
    for (std::size_t region_index=0;region_index<regions.size();++region_index) {
        const auto& r=regions[region_index];
        if (r.slot>=body.slots.size() || !body.slots[r.slot].type.is_object() ||
            !r.type.is_integer() || !storage_bytes(r.type))
            return fail(kNoId,"invalid closed object field region");
        const auto bytes=storage_bytes(r.type);
        const auto size=body.slots[r.slot].type.bytes;
        if ((prior!=kNoId && r.slot<prior) || (prior==r.slot && r.byte_offset<end) ||
            r.byte_offset%bytes || r.byte_offset>size || bytes>size-r.byte_offset)
            return fail(kNoId,"overlapping, unordered or out-of-bounds object field region");
        if(prior!=kNoId && prior!=r.slot && first_array[prior]!=kNoId &&
           end!=body.slots[prior].type.bytes)
            return fail(kNoId,"incomplete fixed array physical element closure");
        if(r.mixed_nested) {
            // Only the actual two-field active record region in one 16B
            // storage slot. No generalized nested object or pointer graph.
            if(r.array_element||body.slots[r.slot].type!=Type::object(16,3))
                return fail(kNoId,"invalid mixed nested physical slot");
            if(prior!=r.slot) {
                if(r.byte_offset||r.type!=Type::scalar(TypeKind::U8)||region_index+1>=regions.size())
                    return fail(kNoId,"mixed nested region lacks exact first U8 field");
                const auto& second=regions[region_index+1];
                if(second.slot!=r.slot||!second.mixed_nested||second.array_element||second.byte_offset!=8||
                   second.type!=Type::scalar(TypeKind::I64)||
                   (region_index+2<regions.size()&&regions[region_index+2].slot==r.slot))
                    return fail(kNoId,"mixed nested region lacks exact second I64 field");
                nested_slot[r.slot]=true;
            } else if(!nested_slot[r.slot]||r.byte_offset!=8||r.type!=Type::scalar(TypeKind::I64))
                return fail(kNoId,"invalid mixed nested child region");
        } else if(has_nested&&nested_slot[r.slot])
            return fail(kNoId,"mixed nested slot cannot contain other physical regions");
        if(r.array_element) {
            if(prior!=r.slot) {
                if(r.byte_offset) return fail(kNoId,"fixed array does not begin at element zero");
                first_array[r.slot]=static_cast<uint32_t>(region_index);
            } else if(first_array[r.slot]==kNoId || regions[first_array[r.slot]].type!=r.type ||
                      r.byte_offset!=end)
                return fail(kNoId,"noncontiguous or mixed fixed array physical elements");
        } else if(prior==r.slot && first_array[r.slot]!=kNoId)
            return fail(kNoId,"array and ordinary field regions cannot mix");
        object[r.slot]=true; prior=r.slot; end=r.byte_offset+bytes;
    }
    if(prior!=kNoId && first_array[prior]!=kNoId && end!=body.slots[prior].type.bytes)
        return fail(kNoId,"incomplete fixed array physical element closure");
    // The source-to-slot binding is independent of the scalar field
    // table. Permit just one ordinary class slot in this mode.
    InstId empty_address=kNoId;
    if(empty) {
        if(!regions.empty()||empty->slot>=body.slots.size()||body.pointer_bytes!=8)
            return fail(kNoId,"missing or conflicting empty local storage");
        const auto& slot=body.slots[empty->slot];
        if(slot.type!=Type::object(1,0)||slot.kind!=SlotKind::Plain||slot.reserved||slot.index)
            return fail(kNoId,"empty local is not ordinary one-byte storage");
        object[empty->slot]=true;
    }
    for (SlotId s=0;s<body.slots.size();++s)
        if (body.slots[s].type.is_object() && !object[s])
            return fail(kNoId,"object storage lacks checked source field regions");
    const auto pointer_temp = [&](Value value) {
        return value.is(ValueKind::Temp) && value.index < body.temps.size() &&
            body.temps[value.index].type.is_pointer();
    };
    const auto pointer_slot = [&](Value value) {
        return value.is(ValueKind::Slot) && value.index < body.slots.size() &&
            body.slots[value.index].type.is_pointer();
    };
    for (auto b : body.layout) {
        if (b >= body.blocks.size()) return fail(kNoId,"invalid alias CFG block");
        auto id = body.blocks[b].first;
        for (;;) {
            if (id >= body.instructions.size() || seen[id])
                return fail(id,"invalid alias instruction chain");
            seen[id] = true; active.push_back(id);
            const auto& inst = body.instructions[id];
            if (inst.op == Opcode::Addr) {
                const auto origin = inst.ops[0];
                if(tls && origin.is(ValueKind::Symbol) && tls->count(origin.index)) {
                    if(inst.flags||inst.result>=body.temps.size()||!body.temps[inst.result].type.is_pointer()||
                       body.temps[inst.result].def!=id||inst.ops[1].kind!=ValueKind::None||
                       inst.ops[2].kind!=ValueKind::None||inst.extra_count)
                        return fail(id,"invalid direct TLS address definition");
                    tls_owner[inst.result]=origin.index;out.address[id]=true;++out.tls_addresses;
                    if(id==body.blocks[b].last)break;id=inst.next;continue;
                }
                if (!origin.is(ValueKind::Slot) || origin.index >= body.slots.size() ||
                    (!body.slots[origin.index].type.is_integer() && !object[origin.index]) ||
                    inst.result >= body.temps.size() || !body.temps[inst.result].type.is_pointer() ||
                    body.temps[inst.result].def != id || inst.ops[1].kind != ValueKind::None ||
                    inst.ops[2].kind != ValueKind::None || inst.extra_count)
                    return fail(id,"address is not a direct scalar local");
                if(empty&&origin.index==empty->slot) {
                    // Both forms materialize the local's address exactly once.
                    // Only value initialization may consume it, immediately
                    // in the same block, to clear this one byte of padding.
                    if(empty_address!=kNoId||inst.flags||inst.sub||inst.order!=MemoryOrder::Relaxed||
                       inst.immediate||inst.type!=body.pointer_type()||inst.result<body.parameter_count||
                       body.temps[inst.result].type!=inst.type||origin!=Value::slot(empty->slot))
                        return fail(id,"noncanonical or duplicate empty local address");
                    empty_address=id;
                    if(empty->value_initialized) {
                        if(id==body.blocks[b].last||inst.next>=body.instructions.size())
                            return fail(id,"empty value initialization lacks adjacent clear");
                        const auto& z=body.instructions[inst.next];
                        if(z.op!=Opcode::ZeroInit||!z.type.is_void()||z.result!=kNoId||
                           z.sub||z.flags||z.order!=MemoryOrder::Relaxed||z.immediate!=1||
                           z.ops[0]!=Value::temp(inst.result)||z.ops[1]!=Value::none()||
                           z.ops[2]!=Value::none()||z.extra_count)
                            return fail(id,"empty value initialization is not one exact clear");
                        out.empty_zero=inst.next;
                    }
                }
                if (object[origin.index]) root[inst.result]=origin.index;
                else temp_owner[inst.result] = origin.index;
                out.address[id] = true;
            }
            if (id == body.blocks[b].last) break;
            id = inst.next;
        }
    }
    if(empty) {
        if(empty_address==kNoId||active.size()!=body.instructions.size())
            return fail(kNoId,"incomplete physical empty storage coverage");
        const auto temp=body.instructions[empty_address].result;
        const auto refers=[&](Value v) {
            return (v.is(ValueKind::Slot)&&v.index==empty->slot)||(v.is(ValueKind::Temp)&&v.index==temp);
        };
        for(auto id:active) {
            const auto& inst=body.instructions[id];
            if(inst.result==temp&&id!=empty_address)return fail(id,"duplicate empty address definition");
            for(unsigned i=0;i<3;++i)
                if(refers(inst.ops[i])&&(i!=0||(id!=empty_address&&id!=out.empty_zero)))
                    return fail(id,"unexpected empty storage use");
        }
        for(auto v:body.operands)if(refers(v))return fail(kNoId,"empty storage in extended operand");
    }
    for (auto id:active) {
        const auto& inst=body.instructions[id];
        if (inst.op!=Opcode::Index) continue;
        const auto base=inst.ops[0], off=inst.ops[1];
        // Remote byte-view projection is checked after its unique parameter
        // spill and reload have been independently reconciled below.
        const bool nested=has_nested&&pointer_temp(base)&&nested_parent[base.index]!=kNoId;
        if(array_view_body&&pointer_temp(base)&&root[base.index]==kNoId&&!nested)continue;
        if (!pointer_temp(base) || (root[base.index]==kNoId&&!nested) ||
            inst.index_bounds()!=IndexBounds::InBounds || !off.is(ValueKind::Integer) ||
            off.index>=body.literals.size() || body.literals[off.index].high ||
            inst.flags || inst.ops[2].kind!=ValueKind::None || inst.extra_count ||
            inst.result>=body.temps.size() || !body.temps[inst.result].type.is_pointer() ||
            body.temps[inst.result].def!=id)
            return fail(id,"unsupported object field address");
        const auto slot=nested?nested_parent[base.index]:root[base.index];
        uint64_t offset=body.literals[off.index].low;
        const bool array=first_array[slot]!=kNoId;
        if(has_nested&&nested_slot[slot]&&!nested) {
            // The actual active union record's sole parent projection is
            // offset zero, not itself a scalar address or a general root.
            if(array||offset||inst.sub!=ir_model::IPK_FIELD||inst.type!=Type::scalar(TypeKind::I8))
                return fail(id,"mixed active record parent is not exact offset zero");
            nested_parent[inst.result]=slot;out.address[id]=true;++out.mixed_nested_projections;continue;
        }
        if(array) {
            const auto& elem=regions[first_array[slot]];
            const auto width=storage_bytes(elem.type);
            if(inst.sub!=ir_model::IPK_ARRAY_ELEMENT || inst.type!=elem.type || !width ||
               offset>=body.slots[slot].type.bytes/width)
                return fail(id,"fixed array physical index has no exact in-range scalar region");
            offset*=width;
        } else if(inst.sub!=ir_model::IPK_FIELD || inst.type!=Type::scalar(TypeKind::I8))
            return fail(id,"unsupported object field address");
        const auto* it=detail::find_checked_slot_region(regions,slot,offset);
        if (!it || it->array_element!=array||it->mixed_nested!=nested)
            return fail(id,"object field address has no checked region");
        field[inst.result]=static_cast<uint32_t>(it-regions.data());
        out.address[id]=true;
    }
    for (auto id : active) {
        const auto& inst = body.instructions[id];
        if (inst.op != Opcode::Store || !inst.type.is_pointer()) continue;
        auto value = inst.ops[0], slot = inst.ops[1];
        if (!pointer_slot(slot) || !pointer_temp(value) ||
            (temp_owner[value.index] == kNoId && (remote[value.index].is_void() || value.index>=body.parameter_count)) ||
            binding[slot.index] != kNoId || !remote_slot[slot.index].is_void() || inst.type != body.slots[slot.index].type)
            return fail(id,"pointer slot has nonlocal, mutable or unsupported binding");
        binding[slot.index] = temp_owner[value.index];
        remote_slot[slot.index]=remote[value.index];
    }
    if(has_mutable)for(const auto& [ref,owner]:*mutable_aliases) {
        if(ref>=binding.size()||owner>=body.slots.size()||!body.slots[ref].type.is_pointer()||
           !body.slots[owner].type.is_integer()||binding[ref]!=owner||!remote_slot[ref].is_void())
            return fail(kNoId,"mutable lexical reference binding differs from its checked actual owner slot");
    }
    for (auto id : active) {
        const auto& inst = body.instructions[id];
        if (inst.op == Opcode::Load && inst.type.is_pointer()) {
            auto slot = inst.ops[0];
            if (!pointer_slot(slot) || (binding[slot.index] == kNoId && remote_slot[slot.index].is_void()) || inst.result >= body.temps.size() ||
                !body.temps[inst.result].type.is_pointer() || body.temps[inst.result].def != id ||
                inst.type != body.slots[slot.index].type)
                return fail(id,"pointer load is not a closed immutable local binding");
            temp_owner[inst.result] = binding[slot.index];
            remote[inst.result]=remote_slot[slot.index];
            if(has_mutable) {
                const auto it=mutable_aliases->find(slot.index);
                if(it!=mutable_aliases->end())mutable_origin[inst.result]=it->second;
            }
        }
    }
    if(array_view_body)for(auto id:active) {
        const auto& inst=body.instructions[id];
        if(inst.op!=Opcode::Index)continue;
        const auto base=inst.ops[0],off=inst.ops[1];
        if(pointer_temp(base)&&(root[base.index]!=kNoId||(has_nested&&nested_parent[base.index]!=kNoId)))continue; // checked local root above
        if(!pointer_temp(base)||remote[base.index]!=view_storage||
           inst.index_bounds()!=IndexBounds::InBounds||inst.sub!=ir_model::IPK_ARRAY_ELEMENT||inst.type!=view_element||
           !off.is(ValueKind::Integer)||off.index>=body.literals.size()||body.literals[off.index].high||body.literals[off.index].low>=4||
           inst.flags||inst.extra_count||inst.ops[2].kind!=ValueKind::None||inst.result>=body.temps.size()||
           !body.temps[inst.result].type.is_pointer()||body.temps[inst.result].def!=id)
            return fail(id,"readonly byte view address is not an exact literal byte cell");
        remote_view_cell[inst.result]=static_cast<uint32_t>(body.literals[off.index].low);
        out.address[id]=true;
    }
    for (auto id : active) {
        const auto& inst = body.instructions[id];
        if (inst.result != kNoId && inst.result < body.temps.size() &&
            body.temps[inst.result].type.is_pointer() && temp_owner[inst.result] == kNoId &&
            root[inst.result]==kNoId && field[inst.result]==kNoId && (!has_nested||nested_parent[inst.result]==kNoId) && remote[inst.result].is_void() && (!array_view_body||remote_view_cell[inst.result]==kNoId) && (!tls||tls_owner[inst.result]==kNoId))
            return fail(id,"pointer-producing instruction outside closed scalar aliases");
        if (inst.extra_count && static_cast<uint64_t>(inst.extra_first)+inst.extra_count > body.operands.size())
            return fail(id,"invalid extended alias operands");
        const std::vector<Type>* call=nullptr;
        if(contracts && inst.op==Opcode::Call && inst.ops[0].is(ValueKind::Symbol)) {
            auto c=contracts->find(inst.ops[0].index);
            if(c!=contracts->end()&&c->second.size()==inst.extra_count&&!inst.flags&&
                inst.ops[1].kind==ValueKind::None&&inst.ops[2].kind==ValueKind::None&&
                (inst.type.is_void()||inst.type.is_integer()))call=&c->second;
        }
        const bool mutable_bool_call=mutable_bool&&call&&mutable_bool->count(inst.ops[0].index);
        const bool array_view_call=array_view&&call&&array_view->count(inst.ops[0].index);
        if(array_view_call&&(call->size()!=2||call->front()!=view_storage||!(*call)[1].is_void()))
            return fail(id,"readonly byte view call lacks exact four-byte signature");
        if(mutable_bool_call&&(call->size()!=1||call->front()!=Type::scalar(TypeKind::U8)))
            return fail(id,"mutable bool call lacks exact one-byte signature");
        for (uint32_t i=0;i<inst.extra_count;++i) {
            const auto value=body.operands[inst.extra_first+i];
            if(call&&!(*call)[i].is_void()) {
                if(!pointer_temp(value))return fail(id,"readonly call lacks an actual pointer argument");
                const auto expected=(*call)[i];
                const auto owner=temp_owner[value.index];
                if(array_view_call) {
                    const auto slot=root[value.index];
                    if(i!=0||slot==kNoId||body.slots[slot].type!=view_storage||first_array[slot]==kNoId||
                       !remote[value.index].is_void()||owner!=kNoId)
                        return fail(id,"readonly byte view call lacks direct checked local four-byte array owner");
                    const auto r=first_array[slot];
                    if(r>regions.size()||regions.size()-r<4)return fail(id,"readonly byte view owner lacks all four physical cells");
                    for(uint32_t cell=0;cell<4;++cell) {
                        const auto& reg=regions[r+cell];
                        if(reg.slot!=slot||!reg.array_element||reg.type!=view_element||reg.byte_offset!=cell)
                            return fail(id,"readonly byte view owner cell identity differs");
                        out.array_view_call_fields[id].push_back(r+cell);
                    }
                    detail::append_slot_call_observation(out.array_view_calls,inst.ops[0].index,slot);
                } else if(mutable_bool_call) {
                    // No remote or forwarded borrow: exactly one direct
                    // local scalar owner, separately checked initialized
                    // by the caller's actual CFG. Actual source/callee/slot
                    // occurrence identity is reconciled by the driver.
                    if(owner==kNoId||body.slots[owner].type!=Type::scalar(TypeKind::U8)||
                       !remote[value.index].is_void())
                        return fail(id,"mutable bool call argument lacks checked direct local owner");
                    out.call_reads[id].push_back(owner);
                    detail::append_slot_call_observation(out.mutable_bool_calls,inst.ops[0].index,owner);
                } else if(owner!=kNoId && body.slots[owner].type==expected)out.call_reads[id].push_back(owner);
                else if(remote[value.index]!=expected)return fail(id,"readonly call argument lacks exact closed referent");
            } else if(pointer_temp(value)||pointer_slot(value))
                return fail(id,"pointer escapes through extended operand");
            else if(call && !(value.is(ValueKind::Temp)&&value.index<body.temps.size()&&body.temps[value.index].type.is_integer()) &&
                    !(value.is(ValueKind::Integer)&&value.index<body.literals.size()))
                return fail(id,"unsupported scalar argument in readonly call");
        }
        if(call)out.proved_calls[id]=true;
        for (int i=0;i<3;++i) {
            auto operand=inst.ops[i];
            if(tls && operand.is(ValueKind::Symbol) && tls->count(operand.index) &&
               !(inst.op==Opcode::Addr&&i==0&&out.address[id]))return fail(id,"private TLS symbol escapes its direct address");
            if (pointer_slot(operand)) {
                if (!(inst.op==Opcode::Load && i==0 && inst.type.is_pointer()) &&
                    !(inst.op==Opcode::Store && i==1 && inst.type.is_pointer()))
                    return fail(id,"pointer slot escapes its binding");
            }
            if (!pointer_temp(operand)) continue;
            if(tls && tls_owner[operand.index]!=kNoId) {
                const auto sym=tls_owner[operand.index];
                if(((inst.op==Opcode::Load&&i==0)||(inst.op==Opcode::Store&&i==1)) &&
                   detail::matches_slot_tls_type(*tls,sym,inst.type)&&!(inst.flags&~IF_TYPED)&&!inst.extra_count&&
                   inst.ops[2].kind==ValueKind::None&&++tls_uses[operand.index]==1) {out.tls_access[id]=sym;continue;}
                return fail(id,"private TLS address escapes or has non-exact/repeated access");
            }
            if(array_view_body&&remote_view_cell[operand.index]!=kNoId) {
                if(inst.op==Opcode::Load&&i==0&&inst.type==view_element&&!(inst.flags&~IF_TYPED)&&
                   !inst.extra_count&&inst.ops[1].kind==ValueKind::None&&inst.ops[2].kind==ValueKind::None) {
                    out.borrowed_load[id]=true;out.array_view_read_offsets.push_back(remote_view_cell[operand.index]);continue;
                }
                return fail(id,"readonly byte view cell escapes or is not a full one-byte read");
            }
            if(array_view_body&&remote[operand.index]==view_storage&&inst.op==Opcode::Index&&i==0&&out.address[id])continue;
            if(has_nested&&nested_parent[operand.index]!=kNoId) {
                if(inst.op==Opcode::Index&&i==0&&out.address[id]&&inst.result<body.temps.size()&&
                   field[inst.result]!=kNoId&&regions[field[inst.result]].mixed_nested&&
                   regions[field[inst.result]].slot==nested_parent[operand.index]&&
                   ++nested_uses[operand.index]==1)continue;
                return fail(id,"mixed active record parent escapes its one checked child projection");
            }
            if (root[operand.index]!=kNoId) {
                if(id==out.empty_zero&&i==0)continue;
                if (inst.op==Opcode::Index && i==0 && out.address[id]) continue;
                return fail(id,"object root address escapes its field projection");
            }
            if (field[operand.index]!=kNoId) {
                const auto r=field[operand.index];
                if (((inst.op==Opcode::Load && i==0)||(inst.op==Opcode::Store && i==1)) &&
                    inst.type==regions[r].type && !(inst.flags & ~IF_TYPED) && !inst.extra_count &&
                    inst.ops[2].kind==ValueKind::None) {
                    out.field_access[id]=r; continue;
                }
                return fail(id,"object field address escapes or access width differs");
            }
            if (inst.op==Opcode::Store && i==0 && inst.type.is_pointer() && pointer_slot(inst.ops[1]))
                continue;
            if (has_mutable && inst.op==Opcode::Store && i==1 && inst.type.is_integer() &&
                mutable_origin[operand.index]!=kNoId && inst.type==body.slots[mutable_origin[operand.index]].type &&
                !(inst.flags&~IF_TYPED) && !inst.extra_count && inst.ops[2].kind==ValueKind::None) {
                out.write_owner[id]=mutable_origin[operand.index];continue;
            }
            if(mutable_bool_body&&inst.op==Opcode::Store&&i==1&&
                remote[operand.index]==Type::scalar(TypeKind::U8)&&inst.type==Type::scalar(TypeKind::U8)&&
                !(inst.flags&~IF_TYPED)&&!inst.extra_count&&inst.ops[2].kind==ValueKind::None) {
                out.mutable_bool_store[id]=true;++out.mutable_bool_writes;continue;
            }
            if (inst.op==Opcode::Load && i==0 && inst.type.is_integer() &&
                remote[operand.index]==inst.type && !(inst.flags&~IF_TYPED) && !inst.extra_count) {
                out.borrowed_load[id]=true;if(mutable_bool_body)++out.mutable_bool_reads;continue;
            }
            if (inst.op==Opcode::Load && i==0 && inst.type.is_integer() &&
                temp_owner[operand.index]!=kNoId &&
                inst.type==body.slots[temp_owner[operand.index]].type) {
                out.read_owner[id] = temp_owner[operand.index];
                continue;
            }
            return fail(id,"pointer escapes or is used by an unsupported access");
        }
    }
    if(has_nested)for(size_t i=0;i<nested_parent.size();++i)
        if(nested_parent[i]!=kNoId&&nested_uses[i]!=1)return fail(kNoId,"mixed parent lacks one checked child projection");
    if(tls)for(size_t i=0;i<tls_owner.size();++i)if(tls_owner[i]!=kNoId&&tls_uses[i]!=1)
        return fail(kNoId,"unused private TLS address");
    return out;
}
}

namespace {
// Only the private typed pair pass below can supply whole-object effects.
// Each entry denotes the first of two adjacent field facts, never padding.
struct PairTransfer {
    std::vector<uint32_t> reads;
    uint32_t write=kNoId;
    // A word-output call writes one field only. The return of its body
    // must read the very same field. Unused in the pair-only path.
    uint32_t read_member=kNoId,write_member=kNoId;
    // Pair and mixed-word transfers use two fields. The independent
    // packed-byte contract authorizes only its own six-field transfers.
    uint8_t members=2;
};
LowirSlotInitPartitions lower_slot_init_partitions_impl(const lowir::FunctionBody& body,
    const ClosedScalarAliases* aliases, const std::vector<LowirObjectFieldRegion>& regions = {},
    const std::vector<PairTransfer>* transfers=nullptr)
{
    using namespace lowir_model;
    LowirSlotInitPartitions out;
    if(aliases) {
        out.tls_addresses=aliases->tls_addresses;
        out.mutable_bool_calls=aliases->mutable_bool_calls;
        out.mutable_bool_reads=aliases->mutable_bool_reads;out.mutable_bool_writes=aliases->mutable_bool_writes;
        out.array_view_calls=aliases->array_view_calls;out.array_view_read_offsets=aliases->array_view_read_offsets;
        for(const auto& fields:aliases->array_view_call_fields)out.array_view_owner_cells+=fields.size();
    }
    auto fail = [&](const char* why, std::uint32_t inst = UINT32_MAX) {
        out.partitions.clear();
        out.unsupported = why;
        out.unsupported_inst = inst;
    };
    const std::size_t capacity = lowir_slot_init_bits_per_partition *
        lowir_slot_init_max_partitions;
    std::vector<SlotFact> facts(body.slots.size(), {lowir_slot_init_max_partitions, 0});
    std::size_t count = 0;
    for (std::size_t s = 0; s < body.slots.size(); ++s) {
        if (!scalar_slot(body.slots[s].type))
            continue;
        if (count == capacity || s >= UINT32_MAX) {
            fail("scalar slot partition limit exceeded");
            return out;
        }
        const auto p = count / lowir_slot_init_bits_per_partition;
        const auto bit = std::uint64_t(1) << (count % lowir_slot_init_bits_per_partition);
        if (p == out.partitions.size())
            detail::append_empty_slot_init_partition(out.partitions);
        facts[s] = {p, bit};
        out.partitions[p].fact_to_slot.push_back(static_cast<std::uint32_t>(s));
        if (!regions.empty()) out.partitions[p].fact_to_field_offset.push_back(UINT64_MAX);
        ++count;
    }
    std::vector<SlotFact> field_facts;
    for (const auto& r:regions) {
        if(count==capacity) { fail("object field partition limit exceeded"); return out; }
        const auto p=count/lowir_slot_init_bits_per_partition;
        const auto bit=uint64_t(1)<<(count%lowir_slot_init_bits_per_partition);
        if(p==out.partitions.size()) detail::append_empty_slot_init_partition(out.partitions);
        field_facts.push_back({p,bit});
        out.partitions[p].fact_to_slot.push_back(r.slot);
        out.partitions[p].fact_to_field_offset.push_back(r.byte_offset);
        ++count;
    }
    out.object_regions=regions.size();
    if(aliases)out.mixed_nested_projections=aliases->mixed_nested_projections;
    if (body.layout.empty()) {
        fail("empty function layout");
        return out;
    }
    // Retain the single-graph behavior for functions with no scalar slots.
    if (out.partitions.empty())
        detail::append_empty_slot_init_partition(out.partitions);
    for (auto& g : out.partitions) {
        StrictNode seed;
        const auto size = g.fact_to_slot.size();
        seed.generate = size == 64 ? UINT64_MAX : (std::uint64_t(1) << size) - 1;
        g.nodes.push_back(seed);
        g.node_to_inst.push_back(UINT32_MAX);
        g.node_locations.push_back({0, 0, 0});
    }

    std::vector<std::uint32_t> first(body.blocks.size(), UINT32_MAX);
    std::vector<std::uint32_t> last(body.blocks.size(), UINT32_MAX);
    std::vector<bool> seen(body.instructions.size(), false);
    std::vector<bool> placed(body.blocks.size(), false);
    auto& shape = out.partitions.front();
    for (auto b : body.layout) {
        if (b >= body.blocks.size() || placed[b]) {
            fail("invalid block layout");
            return out;
        }
        placed[b] = true;
        auto id = body.blocks[b].first;
        while (id != kNoId) {
            if (id >= body.instructions.size() || seen[id]) {
                fail("invalid instruction list", id);
                return out;
            }
            seen[id] = true;
            const auto& inst = body.instructions[id];
            if (inst.location > body.locations.size()) {
                fail("invalid debug location", id);
                return out;
            }
            if (inst.op == Opcode::Switch) {
                // Switch case operands are literal/target pairs, not memory
                // effects. Reject malformed lists before reading any case.
                if (inst.extra_count % 2 != 0 ||
                    (inst.extra_count != 0 && static_cast<std::uint64_t>(inst.extra_first) +
                        inst.extra_count > body.operands.size())) {
                    fail("invalid switch case operands", id);
                    return out;
                }
                for (std::uint32_t k = 0; k < inst.extra_count; k += 2) {
                    const auto key = body.operands[inst.extra_first + k];
                    if (key.kind != ValueKind::Integer || key.index >= body.literals.size() ||
                        body.operands[inst.extra_first + k + 1].kind != ValueKind::Block) {
                        fail("invalid switch case operands", id);
                        return out;
                    }
                }
            } else if (inst.op == Opcode::Call) {
                if (!(aliases && aliases->proved_calls[id]) && !numeric_value_call(body, inst)) {
                    fail("unsupported call or possible alias escape", id);
                    return out;
                }
            } else if (inst.extra_count != 0) {
                fail("extended operands are unsupported", id);
                return out;
            }
            const auto* pair=transfers?&(*transfers)[id]:nullptr;
            const bool pair_copy=pair&&inst.op==Opcode::CopyObject&&pair->write!=kNoId;
            const bool pair_return=pair&&inst.op==Opcode::Return&&!pair->reads.empty();
            const bool closed_address = aliases && aliases->address[id];
            const auto closed_owner = aliases ? aliases->read_owner[id] : kNoId;
            const auto written_owner = aliases&&!aliases->write_owner.empty() ? aliases->write_owner[id] : kNoId;
            const bool empty_clear=aliases&&id==aliases->empty_zero;
            if (!closed_address && !empty_clear && !pair_copy && inst.op != Opcode::Load && inst.op != Opcode::Store && !ordinary_op(inst.op)) {
                fail("unsupported opcode or possible alias escape", id);
                return out;
            }
            int address_operand = -1;
            SlotFact access{lowir_slot_init_max_partitions, 0};
            if (closed_address||pair_return) address_operand = 0;
            else if(aliases&&!aliases->tls_access.empty()&&aliases->tls_access[id]!=kNoId) {
                address_operand=inst.op==Opcode::Load?0:1;
                detail::record_slot_tls_use(out.tls_uses,aliases->tls_access[id],inst.op==Opcode::Load);
            }
            else if (aliases && aliases->borrowed_load[id]) address_operand=0;
            else if(aliases&&!aliases->mutable_bool_store.empty()&&aliases->mutable_bool_store[id])address_operand=1;
            else if(aliases&&!aliases->parser_output_store.empty()&&aliases->parser_output_store[id])address_operand=1;
            else if (closed_owner != kNoId) {
                address_operand = 0;
                if (closed_owner >= facts.size() || facts[closed_owner].bit == 0) {
                    fail("closed alias has no scalar initialization fact",id);
                    return out;
                }
                access = facts[closed_owner];
                ++out.closed_alias_reads;
            } else if(written_owner!=kNoId) {
                address_operand=1;
                if(written_owner>=facts.size()||!facts[written_owner].bit) {
                    fail("mutable lexical reference has no checked owner initialization fact",id);return out;
                }
                access=facts[written_owner];++out.mutable_alias_writes;
            } else if (aliases && aliases->field_access[id]!=kNoId) {
                const auto r=aliases->field_access[id];
                if (r>=field_facts.size()) {fail("field has no initialization fact",id);return out;}
                address_operand=inst.op==Opcode::Load ? 0 : 1;
                access=field_facts[r];
                if(inst.op==Opcode::Load) ++out.object_field_reads;
                else ++out.object_field_writes;
            } else if (inst.op == Opcode::Load || inst.op == Opcode::Store) {
                for (int i = 0; i < 3; ++i) {
                    if (inst.ops[i].kind == ValueKind::Slot) {
                        if (address_operand != -1) {
                            fail("multiple slot operands", id);
                            return out;
                        }
                        address_operand = i;
                    }
                }
                if (address_operand < 0 ||
                    (inst.op == Opcode::Load && address_operand != 0) ||
                    (inst.op == Opcode::Store && address_operand > 1)) {
                    fail("indirect or unsupported memory access", id);
                    return out;
                }
                const auto slot = inst.ops[address_operand].index;
                if (slot >= facts.size() || facts[slot].bit == 0 ||
                    inst.type != body.slots[slot].type) {
                    fail("access is not a full scalar slot access", id);
                    return out;
                }
                access = facts[slot];
            }
            for (int i = 0; i < 3; ++i) {
                if (inst.ops[i].kind == ValueKind::Slot && i != address_operand) {
                    fail("slot address escapes or has unsupported use", id);
                    return out;
                }
            }
            if (shape.nodes.size() >= UINT32_MAX) {
                fail("instruction graph exceeds node index range", id);
                return out;
            }
            const auto n = static_cast<std::uint32_t>(shape.nodes.size());
            const auto previous = last[b];
            if (first[b] == UINT32_MAX)
                first[b] = n;
            last[b] = n;
            for (std::size_t p = 0; p < out.partitions.size(); ++p) {
                auto& g = out.partitions[p];
                StrictNode node;
                if (previous != UINT32_MAX)
                    node.predecessors.push_back(previous);
                if (access.partition == p) {
                    if (inst.op == Opcode::Load)
                        node.use_mask = access.bit;
                    else
                        node.kill = access.bit;
                }
                if(pair) {
                    const auto whole=[&](uint32_t first,uint64_t& mask) {
                        const auto count=pair->members;
                        if((count!=2&&count!=6)||first>=field_facts.size()||
                           field_facts.size()-first<count)return false;
                        for(unsigned k=0;k<count;++k) {
                            if(regions[first].slot!=regions[first+k].slot)return false;
                            const auto& fact=field_facts[first+k];
                            if(fact.partition==p)mask|=fact.bit;
                        }
                        return true;
                    };
                    const auto member=[&](uint32_t id,uint64_t& mask) {
                        if(id==kNoId)return true;
                        if(id>=field_facts.size())return false;
                        if(field_facts[id].partition==p)mask|=field_facts[id].bit;
                        return true;
                    };
                    if(!member(pair->read_member,node.use_mask)||!member(pair->write_member,node.kill)) {
                        fail("output transfer lacks its exact field fact",id);return out;
                    }
                    for(auto read:pair->reads)if(!whole(read,node.use_mask)) {
                        fail("record read lacks exact initialization facts",id);return out;
                    }
                    if(pair->write!=kNoId&&!whole(pair->write,node.kill)) {
                        fail("record write lacks exact initialization facts",id);return out;
                    }
                }
                if(aliases) for(auto owner:aliases->call_reads[id]) {
                    if(owner>=facts.size()||!facts[owner].bit) {fail("readonly call owner lacks initialization fact",id);return out;}
                    if(facts[owner].partition==p)node.use_mask|=facts[owner].bit;
                }
                if(aliases&&!aliases->array_view_call_fields.empty())for(auto cell:aliases->array_view_call_fields[id]) {
                    if(cell>=field_facts.size()||!field_facts[cell].bit) {fail("readonly byte view owner cell lacks initialization fact",id);return out;}
                    if(field_facts[cell].partition==p)node.use_mask|=field_facts[cell].bit;
                }
                g.nodes.push_back(std::move(node));
                g.node_to_inst.push_back(id);
                g.node_locations.push_back(body.location_of(inst));
            }
            if (id == body.blocks[b].last) {
                if (!is_terminator(inst.op)) {
                    fail("block lacks a supported terminator", id);
                    return out;
                }
                break;
            }
            if (is_terminator(inst.op)) {
                fail("terminator before block end", id);
                return out;
            }
            id = inst.next;
        }
        if (first[b] == UINT32_MAX || shape.node_to_inst[last[b]] != body.blocks[b].last) {
            fail("incomplete block instruction list");
            return out;
        }
    }

    for (auto& g : out.partitions)
        g.nodes[first[body.layout.front()]].predecessors.push_back(0);
    for (auto b : body.layout) {
        const auto n = last[b];
        const auto id = shape.node_to_inst[n];
        const auto& term = body.instructions[id];
        auto edge = [&](Value target) {
            if (target.kind != ValueKind::Block || target.index >= first.size() ||
                first[target.index] == UINT32_MAX)
                return false;
            for (auto& g : out.partitions)
                g.nodes[first[target.index]].predecessors.push_back(n);
            return true;
        };
        if (term.op == Opcode::Jump && !edge(term.ops[0])) {
            fail("invalid jump target", id);
            return out;
        }
        if (term.op == Opcode::Branch && (!edge(term.ops[1]) || !edge(term.ops[2]))) {
            fail("invalid branch target", id);
            return out;
        }
        if (term.op == Opcode::Switch) {
            // Every possible target contributes to may-uninitialized facts.
            if (!edge(term.ops[1])) {
                fail("invalid switch target", id);
                return out;
            }
            for (std::uint32_t k = 1; k < term.extra_count; k += 2) {
                if (!edge(body.operands[term.extra_first + k])) {
                    fail("invalid switch target", id);
                    return out;
                }
            }
        }
    }
    return out;
}
} // namespace

#include "native_strict_pair_lowir.inc"
#include "native_strict_integral_lowir.inc"
#include "native_strict_byte_lowir.inc"
#include "native_strict_string_lowir.inc"
#include "native_strict_parser_lowir.inc"
#include "native_strict_parser_forward_lowir.inc"

LowirSlotInitPartitions lower_slot_init_partitions(const lowir::FunctionBody& body)
{
    return lower_slot_init_partitions_impl(body,nullptr);
}

LowirSlotInitPartitions lower_closed_scalar_slot_init_partitions(const lowir::FunctionBody& body)
{
    return lower_closed_object_slot_init_partitions(body,{});
}

LowirSlotInitPartitions lower_closed_object_slot_init_partitions(
    const lowir::FunctionBody& body,const std::vector<LowirObjectFieldRegion>& regions)
{
    auto aliases=prove_closed_scalar_aliases(body,regions);
    if (!aliases.unsupported.empty()) {
        LowirSlotInitPartitions result;
        result.unsupported=std::move(aliases.unsupported);
        result.unsupported_inst=aliases.unsupported_inst;
        return result;
    }
    return lower_slot_init_partitions_impl(body,&aliases,regions);
}

LowirSlotInitPartitions lower_closed_empty_slot_init_partitions(
    const lowir::FunctionBody& body,LowirEmptyStorage empty)
{
    auto aliases=prove_closed_scalar_aliases(body,{},kNoId,nullptr,nullptr,nullptr,nullptr,nullptr,&empty);
    if(!aliases.unsupported.empty()) {
        LowirSlotInitPartitions result;
        result.unsupported=std::move(aliases.unsupported);
        result.unsupported_inst=aliases.unsupported_inst;
        return result;
    }
    return lower_slot_init_partitions_impl(body,&aliases);
}

LowirSlotInitPartitions lower_closed_borrow_slot_init_partitions(
    const lowir::FunctionBody& body,const std::vector<LowirObjectFieldRegion>& regions,
    uint32_t symbol,const LowirBorrowContracts& contracts,const LowirMutableAliases& mutable_aliases,const LowirMutableBoolSymbols* mutable_bool,const LowirArrayViewSymbols* array_view)
{
    auto aliases=prove_closed_scalar_aliases(body,regions,symbol,&contracts,&mutable_aliases,nullptr,mutable_bool,array_view);
    if(!aliases.unsupported.empty()) {
        LowirSlotInitPartitions result;
        result.unsupported=std::move(aliases.unsupported);result.unsupported_inst=aliases.unsupported_inst;
        return result;
    }
    return lower_slot_init_partitions_impl(body,&aliases,regions);
}

LowirSlotInitPartitions lower_closed_lexical_slot_init_partitions(
    const lowir::FunctionBody& body,const std::vector<LowirObjectFieldRegion>& regions,
    const LowirMutableAliases& mutable_aliases,const LowirTlsRegions* tls)
{
    auto aliases=prove_closed_scalar_aliases(body,regions,kNoId,nullptr,&mutable_aliases,tls);
    if(!aliases.unsupported.empty()) {
        LowirSlotInitPartitions result;
        result.unsupported=std::move(aliases.unsupported);result.unsupported_inst=aliases.unsupported_inst;
        return result;
    }
    return lower_slot_init_partitions_impl(body,&aliases,regions);
}

std::vector<LowirInitDiagnostic> slot_init_partition_diagnostics(
    const LowirSlotInitPartitions& graphs,
    const std::vector<StrictFactsResult>& results)
{
    if (!graphs.supported() || graphs.partitions.empty() ||
        graphs.partitions.size() != results.size())
        throw std::invalid_argument("initialization partition results do not match graphs");
    std::vector<LowirInitDiagnostic> out;
    for (std::size_t p = 0; p < results.size(); ++p) {
        const auto& g = graphs.partitions[p];
        const auto& r = results[p];
        if (r.in_facts.size() != g.nodes.size() || r.out_facts.size() != g.nodes.size() ||
            g.node_to_inst.size() != g.nodes.size() || g.node_locations.size() != g.nodes.size())
            throw std::invalid_argument("incomplete initialization partition result");
        for (const auto& d : r.diagnostics) {
            if (d.node_index >= g.nodes.size() || d.fact_id >= g.fact_to_slot.size())
                throw std::invalid_argument("invalid initialization partition diagnostic");
        }
        auto part = init_diagnostics(g, r);
        out.insert(out.end(), part.begin(), part.end());
    }
    detail::order_slot_init_diagnostics(out);
    return out;
}

} } // namespace cxc::gpu_compile
