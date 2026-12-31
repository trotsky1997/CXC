#include "lowir/program.h"
#include <cassert>
#include <cstring>

using namespace lowir;

static void key_for(uint32_t i, char (&key)[32])
{
    for (uint32_t j=0;j<32;++j) key[j]='z';
    key[0]='n'; key[1]=static_cast<char>('a'+i%26);
    key[2]=static_cast<char>('a'+(i/26)%26);
    key[3]=static_cast<char>('0'+i/676);
}

int main()
{
    static_assert(sizeof(Arena)==32 && alignof(Arena)==8);
    Program p;
    assert(p.names.size()==1 && p.names.intern("",0)==0 && p.names.find("",0)==0);
    assert(p.names.length(0)==0 && p.names.spelling(0)[0]=='\0');
    const auto initial=p.arena.bytes_reserved();
    char key[32];
    const char* first=nullptr;
    for (uint32_t i=0;i<700;++i) {
        key_for(i,key);
        assert(p.names.intern(key,32)==i+1);
        if (i==0) first=p.names.spelling(1);
    }
    assert(p.names.size()==701 && p.names.spelling(1)==first && p.arena.bytes_reserved()>initial);
    for (uint32_t i=0;i<700;++i) {
        key_for(i,key);
        assert(p.names.find(key,32)==i+1 && p.names.intern(key,32)==i+1);
        assert(p.names.length(i+1)==32 && p.names.spelling(i+1)[32]=='\0');
        assert(std::memcmp(p.names.spelling(i+1),key,32)==0);
    }
    assert(p.names.size()==701 && p.names.find("missing",7)==0);
    const char counted[3]={'a','\0','b'};
    const auto counted_id=p.names.intern(counted,3);
    assert(counted_id==701 && p.names.find(counted,3)==counted_id);
    assert(p.names.length(counted_id)==3 && p.names.spelling(counted_id)[3]=='\0');
    assert(std::memcmp(p.names.spelling(counted_id),counted,3)==0);

    Signature first_sig{}; first_sig.result=Type::scalar(TypeKind::I32);
    Signature explicit_sig{}; explicit_sig.result=Type::scalar(TypeKind::I64);
    const auto first_id=p.add_signature(first_sig);
    const auto explicit_id=p.add_signature(explicit_sig);
    assert(first_id==0 && explicit_id==1);
    const auto name=p.names.intern("target",6);
    const auto symbol=p.symbol_for(name);
    assert(p.find_symbol(name)==symbol && p.symbol_for(name)==symbol);
    Instruction call{}; call.op=Opcode::Call; call.type=Type::scalar(TypeKind::I32);
    call.result=kNoId;call.next=kNoId;call.order=MemoryOrder::Relaxed;
    call.ops[0]=Value::symbol(symbol);call.ops[1]=call.ops[2]=Value::none();
    assert(p.call_boundary(call)==nullptr);
    p.set_forward_boundary(symbol,first_id);
    assert(p.forward_boundary(symbol)==first_id && p.call_boundary(call)==&p.signatures[first_id]);
    p.declare_function(symbol,SymbolKind::FunctionDeclaration,first_id);
    assert(p.call_boundary(call)==&p.signatures[first_id]);
    call.flags=IF_SIGNATURE;call.immediate=explicit_id;
    assert(p.call_boundary(call)==&p.signatures[explicit_id]);
    call.ops[0]=Value::temp(0);
    assert(p.call_boundary(call)==&p.signatures[explicit_id]);
    call.flags=0;
    assert(p.call_boundary(call)==nullptr);
    const auto address_only=p.symbol_for(p.names.intern("addr",4));
    p.declare_function(address_only,SymbolKind::FunctionDeclaration,kNoId);
    call.ops[0]=Value::symbol(address_only);
    assert(p.call_boundary(call)==nullptr);
    const auto global_id=p.symbol_for(p.names.intern("global",6));
    Global global{};global.typed=true;global.type=Type::scalar(TypeKind::I64);global.init=GlobalInit::None;
    p.declare_global(global_id,SymbolKind::GlobalDeclaration,global);
    call.ops[0]=Value::symbol(global_id);
    assert(p.call_boundary(call)==nullptr);
    return 42;
}
