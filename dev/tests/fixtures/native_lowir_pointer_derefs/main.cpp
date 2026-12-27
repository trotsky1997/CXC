#include "gpu_compile/lowir_pointer_derefs.hpp"
#include <cassert>
using namespace lowir;
using namespace cxc::gpu_compile;
int main()
{
    FunctionBody body;
    LowirPointerOrigins origins;
    assert(lowir_pointer_dereferences(body,origins).empty());
    body.temps.resize(7);
    for(TempId t=0;t<7;++t){
        body.temps[t].type=t==6?Type::scalar(TypeKind::I32):body.pointer_type();
        body.temps[t].def=kNoId;body.temps[t].kind=TempKind::Plain;
    }
    LowirPointerOriginRow r;
    r.temp=0;r.origins={{PointerOriginKind::nullable,kNoId}};origins.rows.push_back(r);
    r.temp=1;r.origins={{PointerOriginKind::slot,0},{PointerOriginKind::nullable,kNoId}};origins.rows.push_back(r);
    r.temp=2;r.unknown=true;r.origins={{PointerOriginKind::nullable,kNoId}};origins.rows.push_back(r);
    r.temp=3;r.origins.clear();origins.rows.push_back(r);
    r.temp=4;r.unknown=false;r.origins={{PointerOriginKind::slot,0}};origins.rows.push_back(r);
    body.instructions.resize(71);body.locations.resize(71);
    for(InstId id=0;id<71;++id){
        Instruction i{};i.op=id%2?Opcode::Store:Opcode::Load;i.result=kNoId;
        i.next=kNoId;i.location=id+1;i.type=Type::scalar(TypeKind::I32);
        i.ops[0]=i.ops[1]=i.ops[2]=Value::none();
        if(i.op==Opcode::Load)i.ops[0]=Value::temp(id%3);
        else {i.ops[0]=Value::temp(4);i.ops[1]=Value::temp(id%3);}
        body.instructions[id]=i;body.locations[id]={1,id+100,id+1,id+2};
        if(id<70)body.blocks.push_back({0,id,id,BlockKind::Plain});
    }
    body.instructions[66].ops[0]=Value::temp(3); // unknown without nullable
    body.instructions[67].ops[1]=Value::temp(5); // missing row
    body.instructions[68].ops[0]=Value::temp(6); // not pointer
    body.instructions[69].ops[0]=Value::temp(0); // store value nullable, address is not
    body.instructions[69].ops[1]=Value::temp(4);
    // Reverse all actual placed blocks; final storage record 70 unplaced.
    for(BlockId b=70;b!=0;)body.layout.push_back(--b);
    body.layout.push_back(0);body.layout.push_back(99);
    const auto rows=lowir_pointer_dereferences(body,origins);
    assert(rows.size()==66);
    for(InstId id=0;id<66;++id){
        const auto& v=rows[id];
        assert(v.instruction==id&&v.address_temp==id%3);
        assert(v.access==(id%2?PointerAccessKind::store:PointerAccessKind::load));
        assert(v.kind==(id%3?PointerDereferenceKind::nullable:PointerDereferenceKind::explicit_null));
        assert(v.location.file==1&&v.location.line==id+100&&v.location.column==id+1&&v.location.scope==id+2);
        assert(v.source_file.empty());
    }
    return 0;
}
