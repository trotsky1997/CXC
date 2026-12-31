#include "gpu_compile/lowir_effect_summary.hpp"
#include <cassert>

using namespace lowir;
using namespace cxc::gpu_compile;

static void check(const LowirEffectSummary& r, size_t lr, size_t lw,
                  size_t ur, size_t uw, size_t calls, size_t unknown,
                  size_t unwind, size_t atomic)
{
    assert(r.local_reads==lr && r.local_writes==lw);
    assert(r.unknown_reads==ur && r.unknown_writes==uw);
    assert(r.calls==calls && r.unknown_calls==unknown);
    assert(r.may_unwind_calls==unwind && r.atomic_operations==atomic);
}

int main()
{
    FunctionBody body;
    LocalInstructionFacts facts;
    check(lowir_effect_summary(body,facts),0,0,0,0,0,0,0,0);
    auto access=[&](PointerAccessKind kind,bool known){
        LowirMemoryAccessRangeInput a;
        a.access=kind;a.known_slot_base=known;
        facts.accesses.push_back(a);
    };
    access(PointerAccessKind::load,true);
    access(PointerAccessKind::load,true);
    access(PointerAccessKind::load,false);
    access(PointerAccessKind::store,true);
    access(PointerAccessKind::store,false);
    access(PointerAccessKind::store,false);
    LocalCallEffect c;
    c.boundary_known=true;c.may_read=true;c.may_write=false;c.may_unwind=false;
    facts.calls.push_back(c);
    c.boundary_known=false;c.may_read=true;c.may_write=true;c.may_unwind=true;
    facts.calls.push_back(c);
    c.boundary_known=true;c.may_read=false;c.may_write=false;c.may_unwind=true;
    facts.calls.push_back(c);
    check(lowir_effect_summary(body,facts),2,1,3,3,3,1,2,0);

    // Real placed instruction records, including a cross-word seen-set boundary.
    body.instructions.resize(71);
    for(InstId id=0;id<71;++id){
        Instruction i{};i.op=Opcode::Return;i.result=kNoId;i.next=id+1;
        body.instructions[id]=i;
    }
    body.instructions[0].op=Opcode::AtomicLoad;
    body.instructions[1].op=Opcode::AtomicStore;
    body.instructions[2].op=Opcode::AtomicExchange;
    body.instructions[63].op=Opcode::AtomicAddFetch;
    body.instructions[64].op=Opcode::AtomicCompareExchange;
    body.instructions[65].op=Opcode::ZeroInit;
    body.instructions[66].op=Opcode::CopyObject;
    body.instructions[67].op=Opcode::Asm;
    body.instructions[70].op=Opcode::AtomicExchange; // not placed
    body.instructions[63].next=70; // explicit last stops before this
    body.instructions[69].next=68; // cycle terminates on prior seen ID
    body.blocks.resize(4);
    body.blocks[0].first=0;body.blocks[0].last=63;
    body.blocks[1].first=64;body.blocks[1].last=kNoId;
    body.blocks[2].first=63;body.blocks[2].last=63; // shared placed ID, already seen
    body.blocks[3].first=100;body.blocks[3].last=kNoId; // invalid first
    body.layout={99,0,2,1,0,3}; // invalid block, duplicates, overlap
    check(lowir_effect_summary(body,facts),2,1,9,10,3,1,2,5);
    // Invalid next is bounded too, independently of last and cycle controls.
    body.instructions[69].next=100;
    check(lowir_effect_summary(body,facts),2,1,9,10,3,1,2,5);
    return 0;
}
