// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "gpu_compile/native_program_call_effects.hpp"
#include "gpu_compile/native_program_caller_abi.hpp"
#include "gpu_compile/native_program_tag_read.hpp"

namespace cxc { namespace gpu_compile {
// Exact same-Program normal/no-unwind sub-observation only. No reachable
// exception path, general lifetime, initialization, noexcept or admission.
struct NativeProgramClosedNoUnwind {
    const char* error="no-closed-program";
    // Ephemeral identity only: never serialized or retained as proof.
    const lowir::Program* live_program=nullptr;
    lowir::SymbolId caller=lowir::kNoId;
    unsigned definitions=0,placed_instructions=0,direct_calls=0,
        provider_destructors=0,caller_destructors=0;
    bool scopedNoUnwindObserved()const{return error==nullptr;}
};
namespace closed_no_unwind_detail {
using namespace lowir;
struct Placed {
    const char* error="placement";
    unsigned instructions=0,calls=0;
    bool observed()const{return error==nullptr;}
};
// Check all actual placed instructions of the exact provider/tag leaf or
// caller-control role against same CFG and use-def order, not a generic
// opcode effect table. Subset scan alone is not the full observation.
inline Placed placed(const FunctionBody& b,const LowirFunctionFacts& f,
        const std::array<NativeProgramCallEffectRow,8>* calls=nullptr) {
    const auto fail=[](const char* why){Placed r;r.error=why;return r;};
    const auto n=b.instructions.size();
    if(!n||n>128||b.blocks.empty()||b.blocks.size()>128||b.layout.empty()||
       f.cfg_stage.state!=FactState::computed||!f.cfg_stage.completed||
       f.use_def_stage.state!=FactState::computed||!f.use_def_stage.completed||
       f.cfg.block_ids!=b.layout||f.use_def_input.instruction_ids.size()!=n)
        return fail("placement evidence");
    std::array<bool,128> seen{},blocks{};
    unsigned count=0,call_count=0,matched=0;
    for(auto bid:b.layout) {
        if(bid>=b.blocks.size()||blocks[bid])return fail("block identity");
        blocks[bid]=true;const auto& block=b.blocks[bid];auto id=block.first;
        for(;;) {
            if(id>=n||seen[id]||count>=n||f.use_def_input.instruction_ids[count]!=id)
                return fail("instruction identity");
            seen[id]=true;++count;const auto& i=b.instructions[id];
            switch(i.op) {
                case Opcode::Load:case Opcode::Index:case Opcode::Return:break;
                case Opcode::Store:if(calls)return fail("caller extra store");break;
                case Opcode::Addr:case Opcode::Compare:case Opcode::Branch:case Opcode::Jump:
                    if(!calls)return fail("leaf extra control");break;
                case Opcode::Call: {
                    if(!calls||!i.ops[0].is(ValueKind::Symbol)||
                       i.ops[1].kind!=ValueKind::None||i.ops[2].kind!=ValueKind::None)
                        return fail("non-closed call");
                    unsigned match=0,which=0;
                    for(unsigned k=0;k<calls->size();++k)if((*calls)[k].call==id) {
                        if((*calls)[k].callee!=i.ops[0].index)return fail("call target identity");
                        ++match;which=k;
                    }
                    if(match!=1||(matched&(1u<<which)))return fail("call coverage");
                    matched|=1u<<which;++call_count;break;
                }
                default:return fail("uncovered or exceptional opcode");
            }
            if(id==block.last){if(i.next!=kNoId)return fail("block terminator");break;}
            id=i.next;
        }
    }
    for(unsigned k=0;k<b.blocks.size();++k)
        if(!blocks[k]&&(b.blocks[k].first!=kNoId||b.blocks[k].last!=kNoId))
            return fail("unplaced block material");
    if(count!=n||call_count!=(calls?8u:0u)||matched!=(calls?255u:0u))
        return fail("instruction/call totals");
    Placed out;out.error=nullptr;out.instructions=count;out.calls=call_count;return out;
}
// Recheck exact source-derived trivial destructor observations and actual
// placed constructor interval. No destructor execution is synthesized.
inline bool lexical_interval(const FunctionBody& b,const NativeProgramLexicalLocal& l,
        const NativeProgramNormalRegions& normal) {
    if(!normal.observed()||l.caller!=normal.caller||l.slot>=normal.owners.size()||
       l.ordinal>=4||!l.source_identity||l.destructor_checks!=3||
       l.cleanup_first||l.cleanup_before||l.cleanup_after||l.full_expression_region||
       l.inert||l.destroyed||l.returned_local||l.static_or_reference||
       l.start_block>=b.blocks.size()||l.start_block!=l.end_block||l.start_after!=kNoId||
       l.slot>=b.slots.size()||b.slots[l.slot].kind!=SlotKind::Plain||
       b.slots[l.slot].type!=Type::object(24,3))return false;
    for(auto symbol:l.destructor_symbols)if(symbol!=kNoId)return false;
    const auto& o=normal.owners[l.slot];const auto n=b.instructions.size();
    if(o.slot!=l.slot||o.provider!=l.callee||o.provider_call!=l.last||l.last>=n||o.tag_call>=n)return false;
    const auto& block=b.blocks[l.start_block];const auto first=block.first;
    if(first>=n||first==l.last)return false;
    const auto& a=b.instructions[first];const auto& c=b.instructions[l.last];
    if(a.op!=Opcode::Addr||a.type!=b.pointer_type()||!(a.ops[0]==Value::slot(l.slot))||
       a.result>=b.temps.size()||b.temps[a.result].def!=first||a.next!=l.last||
       c.op!=Opcode::Call||!(c.ops[0]==Value::symbol(l.callee))||c.extra_count!=2||
       c.extra_first>=b.operands.size()||c.extra_count>b.operands.size()-c.extra_first||
       !(b.operands[c.extra_first]==Value::temp(a.result)))return false;
    auto id=c.next;
    for(unsigned work=0;work<n&&id<n;++work) {
        if(id==o.tag_call)return true;
        if(id==block.last)break;
        id=b.instructions[id].next;
    }
    return false;
}
} // namespace closed_no_unwind_detail

// Consume actual Program-local source records while immutable bodies and
// facts live. Conservative local may-unwind/unknown declaration stay intact.
// No observation from absence of reported EH or projected effects alone.
inline NativeProgramClosedNoUnwind observe_native_program_closed_no_unwind(
        const lowir::Program& p,const LowirFacts& facts,const NativeProgramCallerMemory& memory,
        const NativeProgramNormalRegions& normal,
        const std::array<NativeProgramProviderClosure,3>& providers,
        const std::vector<NativeProgramLexicalLocal>& lexical) {
    using namespace lowir;
    using namespace closed_no_unwind_detail;
    const auto fail=[](const char* why){NativeProgramClosedNoUnwind r;r.error=why;return r;};
    if(!memory.observed()||!normal.observed()||memory.caller!=normal.caller||
       normal.owner_count!=4||lexical.size()!=4||facts.functions.size()!=5)return fail("prerequisite");
    const auto tag=normal.owners[0].tag_accessor;
    const std::array<SymbolId,5> ids{normal.caller,tag,providers[0].site.symbol,
        providers[1].site.symbol,providers[2].site.symbol};
    std::array<const Function*,5> defs{};
    std::array<const LowirFunctionFacts*,5> observed{};
    for(unsigned k=0;k<ids.size();++k) {
        const auto id=ids[k];
        if(id>=p.symbols.size())return fail("definition identity");
        const auto& s=p.symbols[id];
        if(s.kind!=SymbolKind::FunctionDefinition||s.detail>=p.functions.size()||
           !p.functions[s.detail].body)return fail("definition identity");
        defs[k]=&p.functions[s.detail];
        for(unsigned j=0;j<k;++j)
            if(ids[j]==id||defs[j]==defs[k])return fail("duplicate definition");
        for(const auto& f:facts.functions)if(f.symbol==id) {
            if(observed[k])return fail("duplicate function facts");
            observed[k]=&f;
        }
        if(!observed[k])return fail("missing function facts");
    }
    unsigned definitions=0;
    for(std::size_t k=0;k<p.symbols.size();++k)
        if(p.symbols[k].kind==SymbolKind::FunctionDefinition) {
            bool found=false;for(auto id:ids)found|=id==k;
            if(!found)return fail("extra definition");
            ++definitions;
        }
    if(definitions!=5)return fail("definition totals");
    const auto& caller=*defs[0]->body;const auto& cf=*observed[0];
    const auto mem=observe_native_program_caller_memory(p,caller,memory.bindings,
        cf.cfg,cf.use_def_input,cf.use_def,cf.pointer_origins);
    if(!mem.observed())return fail("caller memory closure");
    std::array<bool,4> lexical_verified{};
    for(const auto& l:lexical) {
        if(!lexical_interval(caller,l,normal)||lexical_verified[l.slot])
            return fail("caller source cleanup interval");
        lexical_verified[l.slot]=true;
    }
    std::array<NativeProgramProviderClosure,3> checked{};
    unsigned instructions=0;
    for(unsigned k=0;k<providers.size();++k) {
        auto& dst=checked[k];dst.site=providers[k].site;
        const auto& b=*defs[k+2]->body;const auto& f=*observed[k+2];
        const auto placement=placed(b,f);
        if(!placement.observed())return fail(placement.error);
        dst.writes=observe_native_program_provider_writes(p,dst.site,f.use_def_input,f.use_def);
        if(!dst.writes.observed()||dst.writes.covered_instructions!=placement.instructions||
           dst.site.source_temp>=b.temps.size())return fail("provider body closure");
        dst.lifetime_observed=match_expected_provider_lifetime(dst.site,
            b.temps[dst.site.source_temp].def,dst.writes.returned,b.instructions.size());
        if(!dst.lifetime_observed)return fail("provider source cleanup interval");
        instructions+=placement.instructions;
    }
    const auto& tb=*defs[1]->body;const auto& tf=*observed[1];
    const auto tag_placement=placed(tb,tf);
    if(!tag_placement.observed())return fail(tag_placement.error);
    const auto tag_read=observe_native_program_tag_read(p,tag,tf.use_def_input,tf.use_def);
    if(!tag_read.observed()||tag_read.covered_instructions!=tag_placement.instructions)
        return fail("tag body closure");
    instructions+=tag_placement.instructions;
    auto handoff=observe_native_program_return_handoff(mem,normal,checked,lexical,lexical_verified);
    if(!handoff.observed())return fail("source handoff closure");
    const auto effects=observe_native_program_call_effects(handoff,normal,facts);
    if(!effects.observed())return fail("actual call/effect closure");
    const auto caller_placement=placed(caller,cf,&effects.rows);
    if(!caller_placement.observed())return fail(caller_placement.error);
    const auto abi=seal_native_program_caller_abi(p,normal,effects,facts);
    if(!abi.observed()||!abi.control.observed()||abi.control.graph.count!=caller_placement.instructions||
       caller_placement.calls!=8||handoff.provider_destructors!=11||handoff.caller_destructors!=12)
        return fail("actual caller control/cleanup closure");
    NativeProgramClosedNoUnwind out;out.error=nullptr;out.definitions=definitions;
    out.live_program=&p;out.caller=normal.caller;
    out.placed_instructions=instructions+caller_placement.instructions;out.direct_calls=caller_placement.calls;
    out.provider_destructors=handoff.provider_destructors;out.caller_destructors=handoff.caller_destructors;
    return out;
}
} } // namespace cxc::gpu_compile
