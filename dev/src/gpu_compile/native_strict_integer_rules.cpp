// SPDX-License-Identifier: Apache-2.0
#include "gpu_compile/native_strict_integer_rules.hpp"
#include <algorithm>
#include <array>
#include <limits>
namespace cxc::gpu_compile {
namespace {
using namespace lowir_model;
struct Range {int64_t lo=INT32_MIN,hi=UINT32_MAX;};
using K=TypeKind;using B=BinaryOp;using C=ComparePredicate;
Range all(Type t) {
    switch(t.kind()){
    case K::I32:return {INT32_MIN,INT32_MAX};
    case K::U32:return {0,UINT32_MAX};
    case K::I1:return {0,1};
    case K::U8:return {0,255};
    default:return {};
    }
}
bool scoped(Type t){return t.kind()==K::I32||t.kind()==K::U32;}
bool contains(Range r,int64_t v){return r.lo<=v&&v<=r.hi;}
bool exact(Range r){return r.lo==r.hi;}
bool fits(Range r,Type t){const auto d=all(t);return r.lo>=d.lo&&r.hi<=d.hi;}
Range join(Range a,Range b){return {std::min(a.lo,b.lo),std::max(a.hi,b.hi)};}
Range literal(const lowir::FunctionBody& body,Value v,Type t) {
    if(!v.is(ValueKind::Integer)||v.index>=body.literals.size())return all(t);
    const auto raw=body.literals[v.index].low;
    if(t.kind()==K::I32){const auto bits=raw&UINT32_MAX;const auto n=bits>INT32_MAX?int64_t(bits)-4294967296LL:int64_t(bits);return {n,n};}
    if(t.kind()==K::U32){const auto n=int64_t(raw&UINT32_MAX);return {n,n};}
    if(t.kind()==K::I1){const auto n=int64_t(raw&1);return {n,n};}
    if(t.kind()==K::U8){const auto n=int64_t(raw&255);return {n,n};}
    return all(t);
}
constexpr uint64_t allocation_extent_limit=9223372036854775807ull;
struct State {std::vector<Range> slots;std::vector<uint64_t> wide_upper;bool live=false,allocation_sum_bound=false,signed_low=false,signed_high=false;
    uint32_t range_pairs=0,range_sums=0,range_nonzero=0;
};
// At most three immutable actual parameter identities, indexed 0..2.
// These bit sets have constant size (9 ordered pairs, 27 ordered triples,
// 3 nonzero facts); no generic affine graph or pointer relation.
uint32_t pair_bit(uint32_t offset,uint32_t total){return 1u<<(offset*3+total);}
uint32_t sum_bit(uint32_t total,uint32_t offset,uint32_t count){return 1u<<(total*9+offset*3+count);}
struct RangeRemaining {uint32_t total=UINT32_MAX,offset=UINT32_MAX,block=UINT32_MAX;};
struct InputRangeGuard {uint32_t block=UINT32_MAX;bool bound_on_true=false;uint32_t pair=0,sum=0,nonzero=0;};
// Only two immutable actual parameter origins are admitted to the
// allocation extent relation. No generic affine or pointer arithmetic.
struct RemainingExtent {uint32_t parameter=UINT32_MAX,block=UINT32_MAX;};
struct ExtentGuard {uint32_t block=UINT32_MAX;bool bound_on_true=false;};
struct SignedWideLiteral {bool known=false;int64_t value=0;};
struct SignedWideGuard {uint32_t block=UINT32_MAX;bool bound_on_true=false,lower=false;};
struct WideTest {uint32_t parameter=UINT32_MAX,block=UINT32_MAX;bool bound_on_true=false;uint64_t bound=UINT64_MAX;};
struct Origin {uint32_t slot=UINT32_MAX,version=UINT32_MAX,block=UINT32_MAX;};
struct Test {uint32_t slot=UINT32_MAX,version=UINT32_MAX,block=UINT32_MAX;C predicate=C::Eq;int64_t value=0;};
C reverse(C c){switch(c){case C::Lt:return C::Gt;case C::Le:return C::Ge;case C::Gt:return C::Lt;case C::Ge:return C::Le;case C::Ult:return C::Ugt;case C::Ule:return C::Uge;case C::Ugt:return C::Ult;case C::Uge:return C::Ule;default:return c;}}
C inverse(C c){switch(c){case C::Eq:return C::Ne;case C::Ne:return C::Eq;case C::Lt:return C::Ge;case C::Le:return C::Gt;case C::Gt:return C::Le;case C::Ge:return C::Lt;case C::Ult:return C::Uge;case C::Ule:return C::Ugt;case C::Ugt:return C::Ule;case C::Uge:return C::Ult;}return c;}
Range refine(Range r,C c,int64_t n){
    switch(c){
    case C::Eq:r.lo=std::max(r.lo,n);r.hi=std::min(r.hi,n);break;
    case C::Ne:if(r.lo==n)++r.lo;else if(r.hi==n)--r.hi;break;
    case C::Lt:case C::Ult:r.hi=std::min(r.hi,n-1);break;
    case C::Le:case C::Ule:r.hi=std::min(r.hi,n);break;
    case C::Gt:case C::Ugt:r.lo=std::max(r.lo,n+1);break;
    case C::Ge:case C::Uge:r.lo=std::max(r.lo,n);break;
    }
    return r;
}
// Only the actual closed one-block by-value enum origin. General scalar
// copies, arbitrary slots, address escapes and alternate writes are not
// evidence. The enclosing Native gate also validates every CFG/ABI/ELF use.
bool enum_parameter_comparison(const lowir::FunctionBody& body,lowir::InstId selected) {
    const auto byte=Type::scalar(K::U8);
    if(body.parameter_count!=1||body.temps.empty()||body.temps[0].type!=byte||
       body.slots.size()!=1||body.slots[0].type!=byte||body.layout.size()!=1||
       body.layout.front()>=body.blocks.size()||selected>=body.instructions.size())return false;
    const auto& cmp=body.instructions[selected];
    if(cmp.op!=Opcode::Compare||cmp.type!=byte||cmp.flags||cmp.extra_count||
       cmp.result>=body.temps.size()||body.temps[cmp.result].type!=Type::scalar(K::I64)||
       (cmp.sub!=uint8_t(C::Eq)&&cmp.sub!=uint8_t(C::Ne)&&cmp.sub!=uint8_t(C::Ule))||
       !cmp.ops[0].is(ValueKind::Temp)||cmp.ops[0].index>=body.temps.size()||
       !cmp.ops[1].is(ValueKind::Integer)||cmp.ops[1].index>=body.literals.size()||
       body.literals[cmp.ops[1].index].high||body.literals[cmp.ops[1].index].low>255||
       cmp.ops[2].kind!=ValueKind::None)return false;
    const auto load=body.temps[cmp.ops[0].index].def;
    bool spilled=false,loaded=false,compared=false;
    const auto& block=body.blocks[body.layout.front()];
    auto id=block.first;
    // A linear bounded walk of the actual layout; prohibit any address or
    // second access to the exact parameter slot, even after the comparison.
    for(size_t i=0;i<body.instructions.size();++i) {
        if(id>=body.instructions.size())return false;
        const auto& in=body.instructions[id];
        if(in.extra_count)return false;
        bool slot=false;
        for(const auto& v:in.ops)if(v.is(ValueKind::Slot))slot=true;
        if(in.op==Opcode::Store&&in.type==byte&&in.ops[1].is(ValueKind::Slot)&&
           in.ops[1].index==0&&in.ops[0].is(ValueKind::Temp)&&in.ops[0].index==0&&
           in.ops[2].kind==ValueKind::None&&!in.flags&&!spilled&&!loaded&&!compared)spilled=true;
        else if(id==load&&in.op==Opcode::Load&&in.type==byte&&in.ops[0].is(ValueKind::Slot)&&
           in.ops[0].index==0&&in.ops[1].kind==ValueKind::None&&in.ops[2].kind==ValueKind::None&&
           !in.flags&&in.result==cmp.ops[0].index&&spilled&&!loaded&&!compared)loaded=true;
        else if(slot)return false;
        if(id==selected){if(!loaded||compared)return false;compared=true;}
        if(id==block.last)return spilled&&loaded&&compared;
        id=in.next;
    }
    return false;
}
// A distinct closed local record origin. Source identity and definite
// initialized ownership of the region have been independently proved by
// the driver before this checker. Recheck the actual chain, not a flag:
// one checked 16B slot, zero-byte FIELD projection, complete U8 load and
// Eq/Ne immediate, all in the same currently walked CFG block.
bool enum_record_comparison(const lowir::FunctionBody& body,lowir::InstId selected,
    lowir::SlotId slot,const std::vector<bool>& seen,const lowir::Block& block,bool mixed_nested) {
    const auto byte=Type::scalar(K::U8),ptr=Type::scalar(K::Ptr);
    if(slot>=body.slots.size()||body.slots[slot].type!=Type::object(16,3)||
       selected>=body.instructions.size())return false;
    const auto& cmp=body.instructions[selected];
    if(cmp.op!=Opcode::Compare||cmp.type!=byte||cmp.flags||cmp.extra_count||
       cmp.result>=body.temps.size()||body.temps[cmp.result].type!=Type::scalar(K::I64)||
       (cmp.sub!=uint8_t(C::Eq)&&cmp.sub!=uint8_t(C::Ne))||
       !cmp.ops[1].is(ValueKind::Integer)||cmp.ops[1].index>=body.literals.size()||
       body.literals[cmp.ops[1].index].high||body.literals[cmp.ops[1].index].low>255||
       cmp.ops[2].kind!=ValueKind::None)return false;
    const auto definition=[&](Value v,Type t,Opcode op) {
        if(!v.is(ValueKind::Temp)||v.index>=body.temps.size())return kNoId;
        const auto& temp=body.temps[v.index];
        if(temp.type!=t||temp.def>=body.instructions.size()||!seen[temp.def])return kNoId;
        const auto& in=body.instructions[temp.def];
        return in.op==op&&in.result==v.index?temp.def:kNoId;
    };
    const auto load_id=definition(cmp.ops[0],byte,Opcode::Load);
    if(load_id==kNoId)return false;
    const auto& load=body.instructions[load_id];
    if(load.type!=byte||(load.flags&~IF_TYPED)||load.extra_count||load.next!=selected||
       load.ops[1].kind!=ValueKind::None||load.ops[2].kind!=ValueKind::None)return false;
    const auto index_id=definition(load.ops[0],ptr,Opcode::Index);
    if(index_id==kNoId)return false;
    const auto& index=body.instructions[index_id];const auto offset=index.ops[1];
    if(index.type!=Type::scalar(K::I8)||index.sub!=ir_model::IPK_FIELD||
       index.index_bounds()!=IndexBounds::InBounds||index.flags||index.extra_count||index.next!=load_id||
       index.ops[2].kind!=ValueKind::None||!offset.is(ValueKind::Integer)||
       offset.index>=body.literals.size()||body.literals[offset.index].high||body.literals[offset.index].low)return false;
    // Distinct exact mixed active record path: a zero-offset parent
    // FIELD projection, then the zero-offset byte child, no other depth.
    auto root=index.ops[0];auto first=index_id;
    if(mixed_nested) {
        const auto parent_id=definition(root,ptr,Opcode::Index);
        if(parent_id==kNoId||block.first==parent_id)return false;
        const auto& p=body.instructions[parent_id];const auto o=p.ops[1];
        if(p.type!=Type::scalar(K::I8)||p.sub!=ir_model::IPK_FIELD||p.index_bounds()!=IndexBounds::InBounds||
           p.flags||p.extra_count||p.next!=index_id||p.ops[2].kind!=ValueKind::None||!o.is(ValueKind::Integer)||
           o.index>=body.literals.size()||body.literals[o.index].high||body.literals[o.index].low)return false;
        root=p.ops[0];first=parent_id;
    }
    const auto addr_id=definition(root,ptr,Opcode::Addr);
    if(addr_id==kNoId)return false;
    const auto& addr=body.instructions[addr_id];
    // No chain may cross a block entry. Each actual next edge is exact.
    if(block.first==selected||block.first==load_id||block.first==index_id)return false;
    return addr.type==ptr&&addr.next==first&&addr.ops[0].is(ValueKind::Slot)&&addr.ops[0].index==slot&&
        !addr.flags&&!addr.extra_count&&addr.ops[1].kind==ValueKind::None&&addr.ops[2].kind==ValueKind::None;
}
bool precise_compare(Type t,C c) {
    if(c==C::Eq||c==C::Ne)return scoped(t);
    const bool unsigned_pred=c==C::Ult||c==C::Ule||c==C::Ugt||c==C::Uge;
    return (t.kind()==K::U32&&unsigned_pred)||(t.kind()==K::I32&&!unsigned_pred);
}
}
NativeIntegerRuleResult check_native_integer_rules(const lowir::FunctionBody& body,uint64_t budget,const std::unordered_set<lowir::InstId>* source_operations,
    const std::unordered_map<lowir::InstId,lowir::SlotId>* enum_records,const std::unordered_set<lowir::InstId>* mixed_nested_enum_records){
    NativeIntegerRuleResult out;
    const auto fail=[&](lowir::InstId id,const char* code,const char* why,bool unsupported=true){
        if(out.findings.size()<64)out.findings.push_back({id,code,why,unsupported});
    };
    auto spend=[&](uint64_t count=1){
        if(count>budget-out.work_steps){fail(lowir::kNoId,"CXN0001","Native integer rule proof work budget exceeded");return false;}
        out.work_steps+=count;return true;
    };
    if(body.layout.empty()||body.blocks.size()>4096||body.slots.size()>1024||body.temps.size()>65536 ||
       body.blocks.size()*(body.slots.size()+1)>budget) {
        fail(lowir::kNoId,"CXN0001","Native integer rule state budget exceeded");return out;
    }
    if(enum_records)for(const auto& [id,slot]:*enum_records) {
        if(!spend())return out;
        if(!source_operations||!source_operations->count(id)||id>=body.instructions.size()||
           body.instructions[id].op!=Opcode::Compare||body.instructions[id].type!=Type::scalar(K::U8)||
           slot>=body.slots.size()) {
            fail(id,"CXN0001","invalid typed local enum comparison witness");return out;
        }
    }
    if(mixed_nested_enum_records)for(auto id:*mixed_nested_enum_records) {
        if(!spend())return out;
        if(!enum_records||!enum_records->count(id)) {
            fail(id,"CXN0001","mixed nested enum lacks separate checked local witness");return out;
        }
    }
    // Extra state only for actual typed-source-selected truncations or
    // guarded LP64 allocation additions. Other proofs pay nothing.
    bool narrow=false,allocation_add=false,range_add=false,signed_narrow=false,signed_wide=false;
    if(source_operations)for(auto i:*source_operations) {
        if(!spend())return out;
        if(i<body.instructions.size()) {
            const auto& in=body.instructions[i];
            if(in.op==Opcode::Convert&&in.type.kind()==K::U32&&
               convert_source_type(in).kind()==K::I64)narrow=true;
            if(in.op==Opcode::Binary&&in.type.kind()==K::I64&&in.sub==static_cast<uint8_t>(B::Add)) {
                if(body.parameter_count==3)range_add=true;else allocation_add=true;
            }
            if(in.op==Opcode::Convert&&in.type.kind()==K::I32&&convert_source_type(in).kind()==K::I64)signed_narrow=signed_wide=true;
            const auto pred=static_cast<C>(in.sub);
            if(in.type.kind()==K::I64&&((in.op==Opcode::Unary&&in.sub==static_cast<uint8_t>(UnaryOp::Neg))||
               (in.op==Opcode::Compare&&(pred==C::Lt||pred==C::Le||pred==C::Gt||pred==C::Ge))))signed_wide=true;
        }
    }
    const bool track_wide=narrow||allocation_add||range_add||signed_narrow;
    if(signed_narrow&&(body.parameter_count!=1||body.temps.empty()||body.temps[0].type!=Type::scalar(K::I64))) {
        fail(lowir::kNoId,"CXN0001","signed descriptor narrowing requires one actual LP64 scalar parameter");return out;
    }
    if(allocation_add&&(body.parameter_count!=2||body.temps.size()<2||
       body.temps[0].type!=Type::scalar(K::I64)||body.temps[1].type!=Type::scalar(K::I64))) {
        fail(lowir::kNoId,"CXN0001","allocation extent addition requires exactly two actual LP64 scalar parameters");return out;
    }
    if(range_add&&(body.parameter_count!=3||body.temps.size()<3||body.temps[0].type!=Type::scalar(K::I64)||
       body.temps[1].type!=Type::scalar(K::I64)||body.temps[2].type!=Type::scalar(K::I64))) {
        fail(lowir::kNoId,"CXN0001","input range addition requires exactly three actual LP64 scalar parameters");return out;
    }
    if(track_wide&&(body.parameter_count>1024||body.parameter_count>body.temps.size()||
       body.blocks.size()*uint64_t(body.parameter_count)>budget)) {
        fail(lowir::kNoId,"CXN0001","unsigned LP64 narrowing state budget exceeded");return out;
    }
    std::vector<uint32_t> wide_origin(track_wide?body.temps.size():0,UINT32_MAX);
    std::vector<uint32_t> wide_slot(track_wide?body.slots.size():0,UINT32_MAX);
    std::vector<uint8_t> wide_slot_writes(track_wide?body.slots.size():0,0),wide_slot_bad(track_wide?body.slots.size():0,0);
    std::vector<WideTest> wide_tests(track_wide?body.temps.size():0);
    std::vector<RemainingExtent> remaining(allocation_add?body.temps.size():0);
    std::vector<ExtentGuard> extent_tests(allocation_add?body.temps.size():0);
    std::vector<RangeRemaining> range_remaining(range_add?body.temps.size():0);
    std::vector<InputRangeGuard> range_tests(range_add?body.temps.size():0);
    std::vector<SignedWideLiteral> signed_literals(signed_wide?body.temps.size():0);
    std::vector<SignedWideGuard> signed_tests(signed_narrow?body.temps.size():0);
    if(track_wide) {
        for(uint32_t i=0;i<body.parameter_count;++i)
            if(body.temps[i].type==Type::scalar(K::I64))wide_origin[i]=i;
        // Match the actual one-write scalar parameter spill used by
        // lowering. Any alternate write or address/extra-operand escape
        // makes that slot unusable as an immutable parameter origin.
        for(const auto& in:body.instructions) {
            if(!spend(4))return out;
            for(unsigned j=0;j<3;++j) {
                const auto v=in.ops[j];
                if(!v.is(ValueKind::Slot)||v.index>=wide_slot.size()||
                   body.slots[v.index].type!=Type::scalar(K::I64))continue;
                if(in.op==Opcode::Store&&j==1&&in.type==Type::scalar(K::I64)&&
                   in.flags==IF_TYPED&&!in.extra_count&&in.ops[2].kind==ValueKind::None) {
                    const auto a=in.ops[0];
                    if(wide_slot_writes[v.index]||!a.is(ValueKind::Temp)||
                       a.index>=body.parameter_count||wide_origin[a.index]==UINT32_MAX)
                        wide_slot_bad[v.index]=1;
                    else wide_slot[v.index]=a.index;
                    wide_slot_writes[v.index]=1;
                } else if(!(in.op==Opcode::Load&&j==0&&in.type==Type::scalar(K::I64)&&
                    in.flags==IF_TYPED&&!in.extra_count&&in.ops[1].kind==ValueKind::None&&
                    in.ops[2].kind==ValueKind::None))wide_slot_bad[v.index]=1;
            }
            if(in.extra_count) {
                if(uint64_t(in.extra_first)+in.extra_count>body.operands.size()) {
                    fail(lowir::kNoId,"CXN0001","invalid unsigned LP64 narrowing extended operands");return out;
                }
                if(!spend(in.extra_count))return out;
                for(uint32_t j=0;j<in.extra_count;++j) {
                    const auto v=body.operands[in.extra_first+j];
                    if(v.is(ValueKind::Slot)&&v.index<wide_slot_bad.size())wide_slot_bad[v.index]=1;
                }
            }
        }
        for(uint32_t i=0;i<wide_slot.size();++i)
            if(wide_slot_bad[i]||!wide_slot_writes[i])wide_slot[i]=UINT32_MAX;
    }
    std::vector<State> states(body.blocks.size());
    std::vector<uint32_t> incoming(body.blocks.size()),version(body.slots.size());
    std::vector<bool> placed(body.blocks.size()),seen(body.instructions.size());
    std::vector<std::vector<uint32_t>> successors(body.blocks.size());
    std::vector<Range> temps;temps.reserve(body.temps.size());
    for(const auto& t:body.temps)temps.push_back(all(t.type));
    std::vector<Origin> origins(body.temps.size());
    std::vector<Test> tests(body.temps.size());
    out.state_cells=body.blocks.size()*(body.slots.size()+1)+temps.size();
    if(track_wide)out.state_cells+=body.blocks.size()*uint64_t(body.parameter_count)+
        2*uint64_t(body.temps.size())+3*uint64_t(body.slots.size());
    if(allocation_add)out.state_cells+=body.blocks.size()+2*uint64_t(body.temps.size());
    if(range_add)out.state_cells+=3*uint64_t(body.blocks.size())+2*uint64_t(body.temps.size());
    if(signed_wide)out.state_cells+=body.temps.size();
    if(signed_narrow)out.state_cells+=2*uint64_t(body.blocks.size())+body.temps.size();
    if(!spend(out.state_cells))return out;
    for(auto& s:states) {
        s.slots.reserve(body.slots.size());for(const auto& sl:body.slots)s.slots.push_back(all(sl.type));
        if(track_wide)s.wide_upper.assign(body.parameter_count,UINT64_MAX);
    }
    for(auto b:body.layout){
        if(b>=body.blocks.size()||placed[b]||body.blocks[b].last>=body.instructions.size()){
            fail(lowir::kNoId,"CXN0001","invalid integer rule CFG");return out;}
        placed[b]=true;
        const auto& term=body.instructions[body.blocks[b].last];
        auto edge=[&](Value v){if(!v.is(ValueKind::Block)||v.index>=body.blocks.size())return false;
            successors[b].push_back(v.index);++incoming[v.index];return spend();};
        if(term.op==Opcode::Jump){if(!edge(term.ops[0]))return out;}
        else if(term.op==Opcode::Branch){if(!edge(term.ops[1])||!edge(term.ops[2]))return out;}
        else if(term.op!=Opcode::Return&&term.op!=Opcode::Unreachable){
            fail(body.blocks[b].last,"CXN0001","integer rule CFG outside direct acyclic branch coverage");return out;}
    }
    std::vector<uint32_t> ready,order;
    for(auto b:body.layout)if(!incoming[b])ready.push_back(b);
    while(!ready.empty()){
        const auto b=ready.back();ready.pop_back();order.push_back(b);
        for(auto d:successors[b]){if(!placed[d]){fail(lowir::kNoId,"CXN0001","integer rule CFG target not placed");return out;}if(--incoming[d]==0)ready.push_back(d);}
    }
    if(order.size()!=body.layout.size()){
        fail(lowir::kNoId,"CXN0001","integer rule range proof requires acyclic actual CFG");return out;
    }
    states[body.layout.front()].live=true;
    for(auto b:order){
        auto& state=states[b];
        if(!state.live)continue;
        if(!spend(state.slots.size()+state.wide_upper.size()+1+(range_add?3:0)))return out;
        std::fill(version.begin(),version.end(),0);
        auto value_type=[&](Value v,Type fallback){return v.is(ValueKind::Temp)&&v.index<body.temps.size()?body.temps[v.index].type:fallback;};
        auto get=[&](Value v,Type t)->Range {
            if(v.is(ValueKind::Temp)&&v.index<temps.size()) {
                const auto r=temps[v.index];return fits(r,t)?r:all(t);
            }
            return literal(body,v,t);
        };
        auto forget=[&](){for(uint32_t i=0;i<state.slots.size();++i){state.slots[i]=all(body.slots[i].type);++version[i];}};
        auto id=body.blocks[b].first;
        for(;;){
            if(!spend()||id>=body.instructions.size()||seen[id]){
                fail(id,"CXN0001","invalid or exhausted integer rule instruction walk");return out;}
            seen[id]=true;const auto& in=body.instructions[id];
            const auto r=in.result;const bool result=r<temps.size();
            const auto op=in.op;const auto type=in.type;
            const auto a=in.ops[0],c=in.ops[1];
            if(track_wide&&op==Opcode::Load&&type==Type::scalar(K::I64)&&result&&
               a.is(ValueKind::Slot)&&a.index<wide_slot.size()&&in.flags==IF_TYPED&&
               !in.extra_count&&in.ops[1].kind==ValueKind::None&&in.ops[2].kind==ValueKind::None)
                wide_origin[r]=wide_slot[a.index];
            // LowIR I64 is signless. Only source-matched actual LP64
            // unsigned operations reach this separately checked branch.
            // Never treat its uint64 range as an int64 interval, and
            // never infer an unsigned operation from a naked I64 width.
            if(source_operations&&source_operations->count(id)&&op==Opcode::Compare&&type==Type::scalar(K::U8)) {
                ++out.checks;
                const auto member=enum_records?enum_records->find(id):
                    std::unordered_map<lowir::InstId,lowir::SlotId>::const_iterator{};
                bool proved=false;
                if(enum_records&&member!=enum_records->end()) {
                    const bool nested=mixed_nested_enum_records&&mixed_nested_enum_records->count(id);
                    if(!spend(nested?5:4))return out;
                    proved=enum_record_comparison(body,id,member->second,seen,body.blocks[b],nested);
                    if(!proved)fail(id,"CXN0001","enum equality lacks exact actual checked local byte field comparison");
                }else {
                    if(!spend(body.instructions.size()))return out;
                    proved=enum_parameter_comparison(body,id);
                    if(!proved)fail(id,"CXN0001","enum test lacks exact actual single-spill unsigned-byte parameter comparison");
                }
                if(proved){++out.enum_comparisons;++out.proved;out.proved_instructions.push_back(id);}
            }else if(signed_wide&&source_operations&&source_operations->count(id)&&op==Opcode::Unary&&type==Type::scalar(K::I64)) {
                ++out.checks;
                if(!result||in.sub!=static_cast<uint8_t>(UnaryOp::Neg)||in.flags||in.extra_count||in.ops[1].kind!=ValueKind::None||
                   in.ops[2].kind!=ValueKind::None||!a.is(ValueKind::Integer)||a.index>=body.literals.size()||
                   body.literals[a.index].high||body.literals[a.index].low>uint64_t(INT64_MAX))
                    fail(id,"CXN0001","signed LP64 negation is not a representable actual literal");
                else {
                    signed_literals[r]={true,-static_cast<int64_t>(body.literals[a.index].low)};
                    ++out.wide_signed_literal_negations;++out.proved;out.proved_instructions.push_back(id);
                }
            }else if(signed_narrow&&source_operations&&source_operations->count(id)&&op==Opcode::Convert&&
               type==Type::scalar(K::I32)&&convert_source_type(in)==Type::scalar(K::I64)) {
                ++out.checks;
                const auto param=a.is(ValueKind::Temp)&&a.index<wide_origin.size()?wide_origin[a.index]:UINT32_MAX;
                if(!result||in.sub!=static_cast<uint8_t>(ConvertOp::Trunc)||in.flags||in.extra_count||
                   in.ops[1].kind!=ValueKind::None||in.ops[2].kind!=ValueKind::None||param!=0||!state.signed_low||!state.signed_high)
                    fail(id,"CXN0001","signed LP64 descriptor narrowing lacks both proved bounds on the same actual parameter on every CFG path");
                else {
                    ++out.wide_signed_narrowings;++out.proved;out.proved_instructions.push_back(id);
                    temps[r]={INT32_MIN,INT32_MAX};
                }
            }else if(signed_wide&&source_operations&&source_operations->count(id)&&op==Opcode::Compare&&type==Type::scalar(K::I64)&&
               (static_cast<C>(in.sub)==C::Lt||static_cast<C>(in.sub)==C::Le||static_cast<C>(in.sub)==C::Gt||static_cast<C>(in.sub)==C::Ge)) {
                ++out.checks;
                SignedWideLiteral bound;
                if(c.is(ValueKind::Integer)&&c.index<body.literals.size()&&!body.literals[c.index].high) {
                    const auto bits=body.literals[c.index].low;
                    bound={true,bits<=uint64_t(INT64_MAX)?static_cast<int64_t>(bits):-1-static_cast<int64_t>(UINT64_MAX-bits)};
                } else if(c.is(ValueKind::Temp)&&c.index<signed_literals.size())bound=signed_literals[c.index];
                if(!result||in.flags||in.extra_count||in.ops[2].kind!=ValueKind::None||!bound.known)
                    fail(id,"CXN0001","signed LP64 comparison lacks actual literal bound identity");
                else {
                    ++out.wide_signed_comparisons;++out.proved;out.proved_instructions.push_back(id);
                    const auto pred=static_cast<C>(in.sub);
                    const auto param=a.is(ValueKind::Temp)&&a.index<wide_origin.size()?wide_origin[a.index]:UINT32_MAX;
                    // A lower or upper fact is recorded only on the true
                    // safe branch of this exact compare, for immutable param0.
                    if(signed_narrow&&param==0) {
                        if((pred==C::Lt||pred==C::Ge)&&bound.value>=INT32_MIN)
                            signed_tests[r]={b,pred==C::Ge,true};
                        else if((pred==C::Gt||pred==C::Le)&&bound.value<=INT32_MAX)
                            signed_tests[r]={b,pred==C::Le,false};
                    }
                }
            }else if(narrow&&source_operations&&source_operations->count(id)&&
               op==Opcode::Convert&&type==Type::scalar(K::U32)&&
               convert_source_type(in)==Type::scalar(K::I64)) {
                ++out.checks;
                const auto parameter=a.is(ValueKind::Temp)&&a.index<wide_origin.size()?wide_origin[a.index]:UINT32_MAX;
                if(!result||in.sub!=static_cast<uint8_t>(ConvertOp::Trunc)||in.flags||
                   in.extra_count||in.ops[1].kind!=ValueKind::None||in.ops[2].kind!=ValueKind::None||
                   parameter>=state.wide_upper.size()||state.wide_upper[parameter]>UINT32_MAX)
                    fail(id,"CXN0001","unsigned LP64 narrowing lacks a proved bound on every actual CFG path");
                else {
                    ++out.wide_narrowings;++out.proved;out.proved_instructions.push_back(id);
                    temps[r]={0,int64_t(state.wide_upper[parameter])};
                }
            }else if(type.kind()==K::I64&&source_operations&&source_operations->count(id)) {
                ++out.checks;
                const auto predicate=static_cast<C>(in.sub);
                const bool cmp=op==Opcode::Compare&&(predicate==C::Eq||predicate==C::Ne||
                    predicate==C::Ult||predicate==C::Ule||predicate==C::Ugt||predicate==C::Uge);
                const bool sub=op==Opcode::Binary&&in.sub==static_cast<uint8_t>(B::Sub);
                const bool add=op==Opcode::Binary&&in.sub==static_cast<uint8_t>(B::Add);
                const auto parameter=[&](Value v){return v.is(ValueKind::Temp)&&v.index<wide_origin.size()?wide_origin[v.index]:UINT32_MAX;};
                const auto literal_extent=[&](Value v){return v.is(ValueKind::Integer)&&v.index<body.literals.size()&&
                    !body.literals[v.index].high&&body.literals[v.index].low==allocation_extent_limit;};
                if(!result||in.flags||in.extra_count||in.ops[2].kind!=ValueKind::None||(!cmp&&!sub&&!add))
                    fail(id,"CXN0001","actual unsigned LP64 operation outside checked comparison/subtraction/guarded-addition");
                else if(add) {
                    const auto x=parameter(a),y=parameter(c);
                    if(range_add) {
                        bool proved=false;
                        // The two actual add operands must be exactly the
                        // offset and count of a proved triple, and the
                        // offset's nonzero sentinel precondition must hold.
                        if(x<3&&y<3&&x!=y) {
                            const auto total=3-x-y; // remaining distinct param in {0,1,2}
                            proved=((state.range_nonzero&(1u<<x))&&(state.range_sums&sum_bit(total,x,y)))||
                                   ((state.range_nonzero&(1u<<y))&&(state.range_sums&sum_bit(total,y,x)));
                        }
                        if(!proved)fail(id,"CXN0001","unsigned LP64 input range addition lacks proved same three-parameter bounds and nonzero offset on every actual CFG path");
                        else {++out.wide_range_additions;++out.proved;out.proved_instructions.push_back(id);}
                    }else if(!allocation_add||x>=2||y>=2||x==y||!state.allocation_sum_bound)
                        fail(id,"CXN0001","unsigned LP64 allocation extent addition lacks proved distinct parameter bound on every actual CFG path");
                    else {++out.wide_additions;++out.proved;out.proved_instructions.push_back(id);}
                } else {
                    // Unsigned subtraction is defined modulo 2^64;
                    // no nowrap assertion or signed interval inference.
                    if(cmp) {
                        ++out.wide_comparisons;
                        if(track_wide&&(predicate==C::Ugt||predicate==C::Ule)&&a.is(ValueKind::Temp)&&
                           a.index<wide_origin.size()&&wide_origin[a.index]<body.parameter_count&&
                           c.is(ValueKind::Integer)&&c.index<body.literals.size()&&!body.literals[c.index].high) {
                            wide_tests[r]={wide_origin[a.index],b,predicate==C::Ule,body.literals[c.index].low};
                        }
                        if(range_add&&parameter(a)<3) {
                            const auto x=parameter(a),y=parameter(c);
                            if((predicate==C::Eq||predicate==C::Ne)&&c.is(ValueKind::Integer)&&c.index<body.literals.size()&&
                               !body.literals[c.index].high&&!body.literals[c.index].low)
                                range_tests[r]={b,predicate==C::Ne,0,0,1u<<x};
                            else if((predicate==C::Ugt||predicate==C::Ule)&&y<3&&x!=y)
                                range_tests[r]={b,predicate==C::Ule,pair_bit(x,y),0,0};
                            else if((predicate==C::Ugt||predicate==C::Ule)&&c.is(ValueKind::Temp)&&c.index<range_remaining.size()) {
                                const auto rem=range_remaining[c.index];
                                if(rem.block==b&&rem.total<3&&rem.offset<3&&rem.total!=rem.offset&&x!=rem.total&&x!=rem.offset)
                                    range_tests[r]={b,predicate==C::Ule,0,sum_bit(rem.total,rem.offset,x),0};
                            }
                        }
                        if(allocation_add&&(predicate==C::Ugt||predicate==C::Ule)&&parameter(a)<2&&
                           c.is(ValueKind::Temp)&&c.index<remaining.size()) {
                            const auto rem=remaining[c.index];
                            // The complementary subtraction originated in
                            // this actual block, after the first unsigned
                            // upper-bound guard prevented wrap. The two
                            // parameters must be distinct actual origins.
                            if(rem.parameter<2&&rem.parameter!=parameter(a)&&rem.block==b)
                                extent_tests[r]={b,predicate==C::Ule};
                        }
                    }else {
                        ++out.wide_subtractions;
                        if(allocation_add&&literal_extent(a)&&parameter(c)<2&&state.wide_upper[parameter(c)]<=allocation_extent_limit)
                            remaining[r]={parameter(c),b};
                        if(range_add) {
                            const auto total=parameter(a),offset=parameter(c);
                            if(total<3&&offset<3&&total!=offset&&(state.range_pairs&pair_bit(offset,total)))
                                range_remaining[r]={total,offset,b};
                        }
                    }
                    ++out.proved;out.proved_instructions.push_back(id);
                }
            }else if(op==Opcode::Store) {
                if(c.is(ValueKind::Slot)&&c.index<state.slots.size()){
                    state.slots[c.index]=get(a,body.slots[c.index].type);++version[c.index];
                }else {if(!spend(state.slots.size()))return out;forget();}
            }else if(op==Opcode::Load&&result&&a.is(ValueKind::Slot)&&a.index<state.slots.size()&&scoped(type)&&type==body.slots[a.index].type) {
                temps[r]=state.slots[a.index];origins[r]={a.index,version[a.index],b};
            }else if((op==Opcode::Copy||op==Opcode::Convert||op==Opcode::Const)&&result) {
                const auto from=value_type(a,type);const auto v=get(a,from);
                const auto dest=body.temps[r].type;
                const bool narrow_from=scoped(from)||from.kind()==K::U8||from.kind()==K::I1;
                const bool narrow_dest=scoped(dest)||dest.kind()==K::U8||dest.kind()==K::I1;
                temps[r]=narrow_from&&narrow_dest&&fits(v,dest)?v:all(dest);
            }else if(op==Opcode::Compare&&result&&precise_compare(type,static_cast<C>(in.sub))) {
                auto pred=static_cast<C>(in.sub);auto left=a,right=c;
                if(left.is(ValueKind::Integer)&&right.is(ValueKind::Temp)){std::swap(left,right);pred=reverse(pred);}
                if(left.is(ValueKind::Temp)&&left.index<origins.size()&&right.is(ValueKind::Integer)){
                    const auto origin=origins[left.index];const auto n=literal(body,right,type);
                    if(origin.slot<version.size()&&origin.block==b&&version[origin.slot]==origin.version&&exact(n))
                        tests[r]={origin.slot,origin.version,b,pred,n.lo};
                }
            }else if(op==Opcode::Binary&&scoped(type)) {
                ++out.checks;const auto x=get(a,type),y=get(c,type);const auto kind=static_cast<B>(in.sub);
                bool ok=true;Range rr=all(type);const bool sign=type.kind()==K::I32;
                if(kind==B::Div||kind==B::Mod||kind==B::UDiv||kind==B::UMod){
                    const bool signed_op=kind==B::Div||kind==B::Mod;
                    ok=!contains(y,0)&&(!signed_op||!contains(x,INT32_MIN)||!contains(y,-1));
                    if(!ok){const bool definite=(exact(y)&&y.lo==0)||(signed_op&&exact(x)&&x.lo==INT32_MIN&&exact(y)&&y.lo==-1);
                        fail(id,definite?"CX3004":"CX3005",definite?"invalid integer division or remainder":"integer division or remainder safety is unproved",!definite);}
                }else if(kind==B::Shl||kind==B::Shr||kind==B::UShr){
                    ok=y.lo>=0&&y.hi<32;
                    if(ok&&sign&&kind==B::Shl)ok=x.lo>=0&&x.hi<=((int64_t(INT32_MAX))>>y.hi);
                    if(!ok){const bool definite=y.hi<0||y.lo>=32;
                        fail(id,definite?"CX3006":"CX3007",definite?"invalid shift count":"shift range or signed left shift safety is unproved",!definite);}
                }else if(kind==B::Add||kind==B::Sub||kind==B::Mul){
                    // 32-bit unsigned products require wider host proof
                    // arithmetic. Never perform unsafe target arithmetic.
                    const std::array<__int128,4> v=kind==B::Add?
                      std::array<__int128,4>{__int128(x.lo)+y.lo,__int128(x.lo)+y.hi,__int128(x.hi)+y.lo,__int128(x.hi)+y.hi}:
                      kind==B::Sub?std::array<__int128,4>{__int128(x.lo)-y.lo,__int128(x.lo)-y.hi,__int128(x.hi)-y.lo,__int128(x.hi)-y.hi}:
                      std::array<__int128,4>{__int128(x.lo)*y.lo,__int128(x.lo)*y.hi,__int128(x.hi)*y.lo,__int128(x.hi)*y.hi};
                    const auto [lo,hi]=std::minmax_element(v.begin(),v.end());const auto d=all(type);
                    const bool representable=*lo>=d.lo&&*hi<=d.hi;
                    if(representable)rr={int64_t(*lo),int64_t(*hi)};
                    ok=!sign||representable;
                    if(!ok){const bool definite=*hi<d.lo||*lo>d.hi;
                        fail(id,definite?"CX3009":"CX3008",definite?"signed integer arithmetic overflows":"signed integer range safety is unproved",!definite);}
                }else if(kind==B::And&&sign) {
                    // Actual signed i32 AND by a nonnegative *literal*
                    // mask clears the sign bit; all remaining set bits are
                    // a subset of that mask. This bound belongs to this
                    // result only, then follows ordinary typed spill/load
                    // state. Dynamic or negative masks keep the full range.
                    const auto mask=[&](Value v)->int64_t {
                        if(!v.is(ValueKind::Integer)||v.index>=body.literals.size())return -1;
                        const auto& literal=body.literals[v.index];
                        if(literal.high||literal.low>INT32_MAX)return -1;
                        return static_cast<int64_t>(literal.low);
                    };
                    const auto ma=mask(a),mc=mask(c);
                    if(ma>=0)rr={0,ma};
                    if(mc>=0)rr={0,ma>=0?std::min(ma,mc):mc};
                }else if(kind!=B::And&&kind!=B::Or&&kind!=B::Xor) {
                    ok=false;fail(id,"CXN0001","unsupported actual integer rule operation");
                }
                if(ok){++out.proved;out.proved_instructions.push_back(id);}
                if(result)temps[r]=rr;
            }else if(op==Opcode::Unary&&scoped(type)){
                const auto kind=static_cast<UnaryOp>(in.sub);
                if(kind==UnaryOp::Neg||kind==UnaryOp::BitNot){
                    ++out.checks;const auto x=get(a,type);bool ok=true;
                    if(kind==UnaryOp::Neg&&type.kind()==K::I32){
                        ok=x.lo>INT32_MIN;
                        if(!ok){const bool definite=exact(x)&&x.lo==INT32_MIN;
                            fail(id,definite?"CX3009":"CX3008",definite?"signed minimum negation overflows":"signed negation range safety is unproved",!definite);}
                        if(ok&&result)temps[r]={-x.hi,-x.lo};
                    }
                    if(ok){++out.proved;out.proved_instructions.push_back(id);}
                }
            }else if(op==Opcode::Call){if(!spend(state.slots.size()))return out;forget();}
            if(id==body.blocks[b].last)break;
            id=in.next;
        }
        const auto& term=body.instructions[body.blocks[b].last];
        for(uint32_t j=0;j<successors[b].size();++j) {
            if(!spend(state.slots.size()+state.wide_upper.size()+1+(range_add?3:0)))return out;
            const auto d=successors[b][j];auto& dst=states[d];
            auto source=state.slots;
            auto wide=state.wide_upper;
            bool allocation_sum=state.allocation_sum_bound;
            bool signed_low=state.signed_low,signed_high=state.signed_high;
            uint32_t range_pairs=state.range_pairs,range_sums=state.range_sums,range_nonzero=state.range_nonzero;
            if(track_wide&&term.op==Opcode::Branch&&term.ops[0].is(ValueKind::Temp)&&
               term.ops[0].index<wide_tests.size()) {
                const auto t=wide_tests[term.ops[0].index];
                if(t.parameter<wide.size()&&t.block==b&&((j==0)==t.bound_on_true)&&t.bound<wide[t.parameter]) {
                    wide[t.parameter]=t.bound;
                    if(narrow)++out.wide_narrow_guard_edges;
                    if(allocation_add&&t.bound<=allocation_extent_limit)++out.wide_addition_guard_edges;
                }
            }
            if(allocation_add&&term.op==Opcode::Branch&&term.ops[0].is(ValueKind::Temp)&&term.ops[0].index<extent_tests.size()) {
                const auto t=extent_tests[term.ops[0].index];
                if(t.block==b&&((j==0)==t.bound_on_true)&&!allocation_sum) {
                    allocation_sum=true;++out.wide_addition_guard_edges;
                }
            }
            if(range_add&&term.op==Opcode::Branch&&term.ops[0].is(ValueKind::Temp)&&term.ops[0].index<range_tests.size()) {
                const auto t=range_tests[term.ops[0].index];
                if(t.block==b&&((j==0)==t.bound_on_true)&&
                   ((t.pair&~range_pairs)||(t.sum&~range_sums)||(t.nonzero&~range_nonzero))) {
                    range_pairs|=t.pair;range_sums|=t.sum;range_nonzero|=t.nonzero;++out.wide_range_guard_edges;
                }
            }
            if(signed_narrow&&term.op==Opcode::Branch&&term.ops[0].is(ValueKind::Temp)&&term.ops[0].index<signed_tests.size()) {
                const auto t=signed_tests[term.ops[0].index];
                if(t.block==b&&((j==0)==t.bound_on_true)) {
                    bool& bound=t.lower?signed_low:signed_high;
                    if(!bound){bound=true;++out.wide_signed_guard_edges;}
                }
            }
            if(term.op==Opcode::Branch&&term.ops[0].is(ValueKind::Temp)&&term.ops[0].index<tests.size()){
                const auto t=tests[term.ops[0].index];
                if(t.slot<source.size()&&t.block==b&&version[t.slot]==t.version){
                    auto narrowed=refine(source[t.slot],j==0?t.predicate:inverse(t.predicate),t.value);
                    if(narrowed.lo>narrowed.hi)continue;
                    source[t.slot]=narrowed;
                }
            }
            if(!dst.live){dst.live=true;dst.slots=std::move(source);dst.wide_upper=std::move(wide);dst.allocation_sum_bound=allocation_sum;dst.signed_low=signed_low;dst.signed_high=signed_high;dst.range_pairs=range_pairs;dst.range_sums=range_sums;dst.range_nonzero=range_nonzero;}
            else {
                for(uint32_t i=0;i<source.size();++i)dst.slots[i]=join(dst.slots[i],source[i]);
                // A proof at a merge is a must fact, never the strongest
                // independently observed branch.
                for(uint32_t i=0;i<wide.size();++i)dst.wide_upper[i]=std::max(dst.wide_upper[i],wide[i]);
                dst.allocation_sum_bound=dst.allocation_sum_bound&&allocation_sum;
                dst.signed_low=dst.signed_low&&signed_low;dst.signed_high=dst.signed_high&&signed_high;
                dst.range_pairs&=range_pairs;dst.range_sums&=range_sums;dst.range_nonzero&=range_nonzero;
            }
        }
    }
    return out;
}
}
