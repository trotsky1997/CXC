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
struct State {std::vector<Range> slots;bool live=false;};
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
bool precise_compare(Type t,C c) {
    if(c==C::Eq||c==C::Ne)return scoped(t);
    const bool unsigned_pred=c==C::Ult||c==C::Ule||c==C::Ugt||c==C::Uge;
    return (t.kind()==K::U32&&unsigned_pred)||(t.kind()==K::I32&&!unsigned_pred);
}
}
NativeIntegerRuleResult check_native_integer_rules(const lowir::FunctionBody& body,uint64_t budget,const std::unordered_set<lowir::InstId>* source_operations){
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
    std::vector<State> states(body.blocks.size());
    std::vector<uint32_t> incoming(body.blocks.size()),version(body.slots.size());
    std::vector<bool> placed(body.blocks.size()),seen(body.instructions.size());
    std::vector<std::vector<uint32_t>> successors(body.blocks.size());
    std::vector<Range> temps;temps.reserve(body.temps.size());
    for(const auto& t:body.temps)temps.push_back(all(t.type));
    std::vector<Origin> origins(body.temps.size());
    std::vector<Test> tests(body.temps.size());
    out.state_cells=body.blocks.size()*(body.slots.size()+1)+temps.size();
    if(!spend(out.state_cells))return out;
    for(auto& s:states) {
        s.slots.reserve(body.slots.size());for(const auto& sl:body.slots)s.slots.push_back(all(sl.type));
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
        if(!spend(state.slots.size()+1))return out;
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
            // LowIR I64 is signless. Only source-matched actual LP64
            // unsigned operations reach this separately checked branch.
            // Never treat its uint64 range as an int64 interval, and
            // never infer an unsigned operation from a naked I64 width.
            if(type.kind()==K::I64&&source_operations&&source_operations->count(id)) {
                ++out.checks;
                const auto predicate=static_cast<C>(in.sub);
                const bool cmp=op==Opcode::Compare&&(predicate==C::Eq||predicate==C::Ne||
                    predicate==C::Ult||predicate==C::Ule||predicate==C::Ugt||predicate==C::Uge);
                const bool sub=op==Opcode::Binary&&in.sub==static_cast<uint8_t>(B::Sub);
                if(!result||in.flags||in.extra_count||in.ops[2].kind!=ValueKind::None||(!cmp&&!sub))
                    fail(id,"CXN0001","actual unsigned LP64 operation outside checked comparison/subtraction");
                else {
                    // Unsigned subtraction is defined modulo 2^64;
                    // no nowrap assertion or signed interval inference.
                    if(cmp)++out.wide_comparisons;else ++out.wide_subtractions;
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
            if(!spend(state.slots.size()+1))return out;
            const auto d=successors[b][j];auto& dst=states[d];
            auto source=state.slots;
            if(term.op==Opcode::Branch&&term.ops[0].is(ValueKind::Temp)&&term.ops[0].index<tests.size()){
                const auto t=tests[term.ops[0].index];
                if(t.slot<source.size()&&t.block==b&&version[t.slot]==t.version){
                    auto narrowed=refine(source[t.slot],j==0?t.predicate:inverse(t.predicate),t.value);
                    if(narrowed.lo>narrowed.hi)continue;
                    source[t.slot]=narrowed;
                }
            }
            if(!dst.live){dst.live=true;dst.slots=std::move(source);}
            else for(uint32_t i=0;i<source.size();++i)dst.slots[i]=join(dst.slots[i],source[i]);
        }
    }
    return out;
}
}
