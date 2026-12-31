#include "gpu_compile/native_program_normal_regions.hpp"
#include "gpu_compile/native_program_scope_evaluation.hpp"
#include "gpu_compile/native_program_return_handoff.hpp"
#include "gpu_compile/native_program_call_effects.hpp"
#include "gpu_compile/native_program_caller_abi.hpp"
#include "gpu_compile/native_formal_proof.hpp"
#include "gpu_compile/native_program_layout_source.hpp"
#include "gpu_compile/native_program_closed_no_unwind.hpp"
#include "gpu_compile/native_program_active_init.hpp"
#include "gpu_compile/native_program_scoped_lifetime.hpp"
#include "gpu_compile/native_program_caller_memory.hpp"
#include "gpu_compile/native_program_guard_edge.hpp"
#include "gpu_compile/native_program_tag_read.hpp"
#include "gpu_compile/native_program_provider_writes.hpp"
// SPDX-License-Identifier: Apache-2.0
#include "gpu_compile/lowir_facts.hpp"
#include "gpu_compile/native_strict_lifetime_policy.hpp"
#include "support/dump_output.h"
#include "support/quoted_byte_runs.h"
#if __STDC_HOSTED__
#include "../../../sdk/runtime/include/cx/native_decimal_tail.hpp" // maintenance source identity
#else
#include <cx/native_decimal_tail.hpp> // selected Native canonical identity
#endif
#include <stdexcept>
#include <utility>

namespace cxc { namespace gpu_compile {
namespace {
using cxc::support::byte_output::write_report;

// One renderer, two actual destinations: a borrowed concrete output or
// the bounded caller-owned string staging required by resident reports.
// On failure no further bytes are written. No stream ABI or ownership transfer.
class FactJsonSink {
    cxc::support::DumpOutput* stream_=nullptr;
    std::string* text_=nullptr;
    std::size_t remaining_=0;
    bool ok_=true;
public:
    explicit FactJsonSink(cxc::support::DumpOutput& stream):stream_(&stream) {}
    FactJsonSink(std::string& text,std::size_t limit):text_(&text),remaining_(limit) {}
    FactJsonSink(const FactJsonSink&)=delete;
    FactJsonSink& operator=(const FactJsonSink&)=delete;
    bool good() const {return ok_ && (!stream_ || cxc::support::byte_output::good(*stream_));}
    bool write(const char* data,std::size_t count) {
        if(!good() || (!data && count)) return ok_=false;
        if(!count) return true;
        if(stream_) return ok_=cxc::support::byte_output::write_data(*stream_,data,count);
        if(count>remaining_) return ok_=false;
        text_->append(data,count);remaining_-=count;return true;
    }
};
// ADL supplies the two actual counted byte primitives to the existing
// byte_output::write_report and its typed part dispatch.
bool write_data(FactJsonSink& output,const char* bytes,std::size_t count) {
    return output.write(bytes,count);
}
bool write_number(FactJsonSink& output,unsigned long long value) {
    char digits[21];const auto first=cx::rt::native_decimal_tail(digits,value,false);
    return output.write(digits+first,21-first);
}
bool write_number(FactJsonSink& output,long long value) {
    const bool negative=value<0;
    const auto magnitude=negative?0ULL-static_cast<unsigned long long>(value):static_cast<unsigned long long>(value);
    char digits[21];const auto first=cx::rt::native_decimal_tail(digits,magnitude,negative);
    return output.write(digits+first,21-first);
}

const char* device_name(Device device) { return device==Device::cpu?"cpu":device==Device::gpu?"gpu":"auto"; }
const char* state_name(FactState state) {
    switch(state) { case FactState::computed:return "computed"; case FactState::empty:return "empty"; case FactState::unsupported:return "unsupported"; case FactState::error:return "error"; }
    return "error";
}
bool quote_data(FactJsonSink& output,const char* data,std::size_t size) {
    auto emit=[&](const char* part,std::size_t count){return output.write(part,count);};
    auto raw_high=[](std::size_t)->std::size_t{return 1;};
    return cxc::support::emit_quoted_bytes(emit,data,size,cxc::support::QuoteControls::short_lf_cr_tab,raw_high);
}
bool quote(FactJsonSink& output,const std::string& text) {
    return quote_data(output,text.data(),text.size());
}
bool quote(FactJsonSink& output,const char* text) {
    return quote_data(output,text,std::char_traits<char>::length(text));
}
template<class T> bool numbers(FactJsonSink& output,const std::vector<T>& values) {
    { if(!write_report(output, '[')) return false; }
    for (std::size_t i=0;i<values.size();++i) { if(i) { if(!write_report(output, ',')) return false; } { if(!write_report(output, static_cast<std::uint64_t>(values[i]))) return false; } }
    { if(!write_report(output, ']')) return false; }
    return output.good();
}
bool id_or_null(FactJsonSink& output,std::uint32_t id) { if(id==lowir::kNoId) { if(!write_report(output, "null")) return false; } else { if(!write_report(output, id)) return false; }     return output.good();
}
bool stage_fields(FactJsonSink& output,const FactStage& stage) {
    { if(!write_report(output, "\"status\":")) return false; } { if(!quote(output,state_name(stage.state))) return false; } { if(!write_report(output, ",\"requested\":")) return false; } { if(!quote(output,device_name(stage.requested))) return false; }
    { if(!write_report(output, ",\"device\":")) return false; } if(stage.completed) { if(!quote(output,device_name(stage.used))) return false; } else { if(!write_report(output, "null")) return false; }
    { if(!write_report(output, ",\"attempted\":", (stage.attempted?"true":"false"), ",\"completed\":", (stage.completed?"true":"false"), ",\"fallback\":", (stage.fallback?"true":"false"))) return false; }
    if(!stage.message.empty()) { { if(!write_report(output, ",\"message\":")) return false; } { if(!quote(output,stage.message)) return false; } }
    return output.good();
}
const char* source_name(LowIrValueSource source) {
    switch(source) { case LowIrValueSource::temporary:return "temporary"; case LowIrValueSource::slot:return "slot"; case LowIrValueSource::parameter:return "parameter"; case LowIrValueSource::result:return "result"; }
    return "unknown";
}
const char* fold_status(FoldStatus status) { return status==FoldStatus::folded?"folded":status==FoldStatus::overflow?"overflow":"invalid"; }
bool effect_domain_json(FactJsonSink& output,const LowirEffectDomain& effect) {
    { if(!write_report(output, "{\"observedLocalReads\":", (effect.local_reads?"true":"false"), ",\"observedLocalWrites\":", (effect.local_writes?"true":"false"), ",\"mayReadNonlocalMemory\":", (effect.nonlocal_reads?"true":"false"), ",\"mayWriteNonlocalMemory\":", (effect.nonlocal_writes?"true":"false"), ",\"hasCalls\":", (effect.calls?"true":"false"), ",\"mayUnwind\":", (effect.may_unwind?"true":"false"), ",\"mayHaveAtomicOperations\":", (effect.atomics?"true":"false"), ",\"hasExplicitThrow\":", (effect.explicit_throw?"true":"false"), ",\"hasExplicitResume\":", (effect.explicit_resume?"true":"false"), ",\"hasDeclaredNoReturnCall\":", (effect.declared_noreturn_call?"true":"false"), '}')) return false; }
    return output.good();
}
bool effect_counts_json(FactJsonSink& output,const LowirEffectSummary& effect) {
    { if(!write_report(output, "{\"localReads\":", effect.local_reads, ",\"localWrites\":", effect.local_writes, ",\"unknownReads\":", effect.unknown_reads, ",\"unknownWrites\":", effect.unknown_writes, ",\"calls\":", effect.calls, ",\"unknownCalls\":", effect.unknown_calls, ",\"atomicOperations\":", effect.atomic_operations, ",\"mayUnwindCalls\":", effect.may_unwind_calls, '}')) return false; }
    return output.good();
}
const char* effect_call_kind(LowirCallTargetKind kind) {
    switch(kind) {
    case LowirCallTargetKind::defined_function:return "defined-function";
    case LowirCallTargetKind::external_function:return "external-function";
    case LowirCallTargetKind::unresolved:return "unresolved";
    case LowirCallTargetKind::indirect:return "indirect";
    }
    return "unresolved";
}

const lowir::Function* group_definition(const lowir::Program& program,lowir::SymbolId s) {
    if(s>=program.symbols.size())return nullptr;
    const auto& sym=program.symbols[s];
    if(sym.kind!=lowir::SymbolKind::FunctionDefinition||sym.detail>=program.functions.size())return nullptr;
    const auto& f=program.functions[sym.detail];
    return f.body?&f:nullptr;
}
const LowirFunctionFacts* group_facts(const LowirFacts& facts,lowir::SymbolId s) {
    for(const auto& f:facts.functions)if(f.symbol==s)return &f;
    return nullptr;
}
bool group_field_json(FactJsonSink& output,const NativeProgramFieldSite& r) {
    return write_report(output,"{\"instruction\":",r.instruction,",\"offset\":",r.offset,
        ",\"width\":",r.width,",\"depth\":",r.depth,'}');
}
bool group_use(const LowirFunctionFacts& f,lowir::InstId i) {
    for(auto x:f.use_def_input.instruction_ids)if(x==i)return true;
    return false;
}
bool group_store_address(const lowir::FunctionBody& body,lowir::Value v,const NativeProgramFieldSite& site) {
    for(unsigned depth=0;depth<site.depth;++depth) {
        if(!v.is(lowir::ValueKind::Temp)||v.index>=body.temps.size())return false;
        const auto def=body.temps[v.index].def;
        if(def>=body.instructions.size())return false;
        const auto& i=body.instructions[def];
        if(i.result!=v.index||i.op!=lowir::Opcode::Index||i.type!=lowir::Type::scalar(lowir::TypeKind::I8)||
            i.sub!=ir_model::IPK_FIELD||i.index_bounds()!=lowir::IndexBounds::InBounds||
            i.flags||i.extra_count||!i.ops[1].is(lowir::ValueKind::Integer)||i.ops[1].index>=body.literals.size())return false;
        const auto& lit=body.literals[i.ops[1].index];
        if(lit.high||lit.low!=(depth?0:site.offset))return false;
        v=i.ops[0];
    }
    return v.is(lowir::ValueKind::Temp)&&v.index==0;
}
// Actual interval in the retained normal caller body, bound to the same
// owner/provider/tag as the separately verified normal-region association.
bool group_lexical_local(const lowir::Program& program,const NativeProgramLexicalLocal& l,
        const NativeProgramNormalRegions& normal) {
    using namespace lowir;
    if(!normal.observed()||l.caller!=normal.caller||l.slot>=normal.owners.size()||
        l.ordinal>=4||!l.source_identity||l.destructor_checks!=3||l.destroyed||l.returned_local||
        l.static_or_reference||l.cleanup_first||l.cleanup_before||l.cleanup_after||
        l.start_block!=l.end_block)return false;
    const auto& owner=normal.owners[l.slot];const auto* f=group_definition(program,l.caller);
    if(!f||owner.slot!=l.slot||owner.provider!=l.callee||owner.provider_call!=l.last)return false;
    const auto& b=*f->body;
    if(l.start_block>=b.blocks.size()||l.last>=b.instructions.size()||owner.tag_call>=b.instructions.size())return false;
    const auto& block=b.blocks[l.start_block];auto first=block.first;
    if(l.start_after!=kNoId) {
        unsigned work=0;
        while(first!=l.start_after&&first!=block.last&&first<b.instructions.size()&&work++<b.instructions.size())
            first=b.instructions[first].next;
        if(first!=l.start_after||first>=b.instructions.size())return false;
        first=b.instructions[first].next;
    }
    if(first>=b.instructions.size()||first==l.last)return false;
    const auto& addr=b.instructions[first];const auto& call=b.instructions[l.last];
    if(addr.op!=Opcode::Addr||addr.type!=b.pointer_type()||!(addr.ops[0]==Value::slot(l.slot))||
        addr.result>=b.temps.size()||addr.next!=l.last||call.op!=Opcode::Call||
        !(call.ops[0]==Value::symbol(l.callee))||call.extra_count!=2||call.extra_first>=b.operands.size()||
        !(b.operands[call.extra_first]==Value::temp(addr.result)))return false;
    auto at=call.next;unsigned work=0;
    while(at!=owner.tag_call&&at!=block.last&&at<b.instructions.size()&&work++<b.instructions.size())
        at=b.instructions[at].next;
    return at==owner.tag_call;
}
// Typed bounded evaluation. Only the renderer sees JSON; the candidate
// consumes the same actual proof kernel and numeric seal directly.
struct NativeProgramScopeEvaluation {
    struct TagObservation {lowir::SymbolId symbol;NativeProgramTagRead summary;};
    struct ProviderObservation {NativeProgramProviderWrites summary;bool signature,stores;};
    struct ReadObservation {
        bool callee,read,accessor_observed,provider_guard;
        unsigned calls,tag_calls;lowir::InstId call,tag_call;
        NativeProgramGuardEdge guard;
    };
    struct Unit {
        std::vector<ProviderObservation> providers;
        std::vector<ReadObservation> reads;
        unsigned guard_builds=0,guard_checks=0,guard_reuses=0,lexical_observed=0;
        NativeProgramCallerMemory memory;
        NativeProgramNormalRegions normal;
        std::vector<bool> lexical;
        NativeProgramReturnHandoff handoff;
        NativeProgramCallEffectReconciliation effect;
        NativeProgramClosedNoUnwind closed;
        NativeProgramActiveInit active_init;
        NativeProgramScopedLifetimeSeal scoped_lifetime;
    };
    std::vector<TagObservation> tags;
    std::array<NativeProgramLayoutDataObservation,2> layout_data{};
    std::array<Unit,2> units{};
    NativeProgramCallerAbiSeal seal;
    bool valid=true,seal_attempted=false;
};
NativeProgramScopeEvaluation evaluate_group_sites(const lowir::Program& program,
    const LowirFacts& facts,const NativeProgramSites& sites,bool include_seal) {
    NativeProgramScopeEvaluation out;
    // At most the actually consumed bounded provider/read rows. Summaries
    // and identities are Program-local, never derived from report strings.
    struct ProviderObservation {const NativeProgramProviderSite* site;NativeProgramProviderWrites summary;};
    std::vector<ProviderObservation> providers;
    auto& tags=out.tags;
    auto& layout_data=out.layout_data;
    for(unsigned i=0;i<sites.size();++i)layout_data[i]=observe_native_program_layout_data(program,sites,i);
    for(const auto& unit:sites) {
        for(const auto& r:unit.providers) {
            NativeProgramProviderWrites summary;const auto* f=group_facts(facts,r.symbol);
            if(f&&f->use_def_stage.state==FactState::computed&&f->use_def_stage.completed&&
               f->cfg_stage.state==FactState::computed&&f->cfg_stage.completed)
                summary=observe_native_program_provider_writes(program,r,f->use_def_input,f->use_def);
            else summary.error="unavailable-analysis";
            providers.push_back({&r,summary});
        }
        for(const auto& r:unit.reads) {
            bool seen=false;for(const auto& tag:tags)if(tag.symbol==r.boolean_getter)seen=true;
            if(seen)continue;
            NativeProgramTagRead summary;const auto* f=group_facts(facts,r.boolean_getter);
            if(f&&f->use_def_stage.state==FactState::computed&&f->use_def_stage.completed&&
               f->cfg_stage.state==FactState::computed&&f->cfg_stage.completed)
                summary=observe_native_program_tag_read(program,r.boolean_getter,f->use_def_input,f->use_def);
            else summary.error="unavailable-analysis";
            tags.push_back({r.boolean_getter,summary});
        }
    }
    for(unsigned unit=0;unit<sites.size();++unit) {
        const auto& u=sites[unit];auto& evaluated=out.units[unit];
        for(size_t n=0;n<u.providers.size();++n) {
            const auto& r=u.providers[n];const auto* f=group_definition(program,r.symbol);
            const auto* facts_row=group_facts(facts,r.symbol);
            const auto* sig=f&&f->signature<program.signatures.size()?&program.signatures[f->signature]:nullptr;
            const auto* args=sig&&sig->parameter_count==2&&sig->first_parameter<program.parameters.size()&&
                sig->parameter_count<=program.parameters.size()-sig->first_parameter?program.parameters_of(*sig):nullptr;
            bool signature=args&&sig->result.is_void()&&args[0].pass==ir_model::PPM_INDIRECT_RESULT&&
                args[0].alias==ir_model::PALM_EXCLUSIVE_RESULT&&args[0].type==program.pointer_type()&&
                args[0].type.pointer_bytes()==8&&args[0].object_bytes==24&&args[1].pass==ir_model::PPM_DIRECT&&
                args[1].type==lowir::Type::scalar(lowir::TypeKind::I64);
            bool stores=f&&facts_row&&r.count==(r.error?3:2)&&r.parameter<f->body->slots.size()&&
                r.source_temp<f->body->temps.size()&&f->body->slots[r.parameter].type==lowir::Type::scalar(lowir::TypeKind::I64);
            if(stores) {
                const auto def=f->body->temps[r.source_temp].def;
                stores=def<f->body->instructions.size()&&group_use(*facts_row,def)&&
                    f->body->instructions[def].op==lowir::Opcode::Load&&
                    f->body->instructions[def].ops[0].is(lowir::ValueKind::Slot)&&
                    f->body->instructions[def].ops[0].index==r.parameter;
            }
            if(stores)for(unsigned j=0;j<r.count;++j) {
                const auto& a=r.stores[j];
                if(a.instruction>=f->body->instructions.size()||!group_use(*facts_row,a.instruction)) {stores=false;break;}
                const auto& inst=f->body->instructions[a.instruction];
                if(inst.op!=lowir::Opcode::Store||(a.width!=1&&a.width!=8)||
                    inst.type!=lowir::Type::scalar(a.width==1?lowir::TypeKind::U8:lowir::TypeKind::I64)||
                    !group_store_address(*f->body,inst.ops[1],a)||
                    (a.width==8&&(!inst.ops[0].is(lowir::ValueKind::Temp)||inst.ops[0].index!=r.source_temp))) {stores=false;break;}
            }
            NativeProgramProviderWrites summary;
            for(const auto& observed:providers)if(observed.site==&r)summary=observed.summary;
            evaluated.providers.push_back({summary,signature,stores});
        }
        NativeProgramCallerMemoryInput memory_input{};
        std::array<NativeProgramNormalRegionContext,6> normal_context{};
        unsigned memory_rows=0;bool memory_prerequisites=true;
        struct GuardReadObservation {
            const lowir::Function* f;const LowirFunctionFacts* ff;
            bool callee,read,accessor_observed,provider_guard,eligible;
            unsigned calls,tag_calls;lowir::InstId call,tag_call;
            const NativeProgramProviderWrites* selected_provider;
            const NativeProgramTagRead* selected_tag;
        };
        std::vector<GuardReadObservation> observations;
        for(size_t n=0;n<u.reads.size();++n) {
            const auto& r=u.reads[n];const auto* f=group_definition(program,r.caller);
            const auto* callee=group_definition(program,r.callee);const auto* ff=group_facts(facts,r.caller);
            bool read=false;unsigned calls=0;lowir::InstId call=lowir::kNoId;
            unsigned tag_calls=0;lowir::InstId tag_call=lowir::kNoId;
            bool accessor_observed=false,provider_guard=false;unsigned provider_rows=0;
            const NativeProgramProviderWrites* selected_provider=nullptr;
            const NativeProgramTagRead* selected_tag=nullptr;
            for(const auto& t:tags)if(t.symbol==r.boolean_getter) {
                accessor_observed=t.summary.observed();selected_tag=&t.summary;
            }
            for(const auto& p:providers)if(p.site->symbol==r.callee) {
                ++provider_rows;provider_guard=p.summary.observed()&&r.guard_bit==(p.site->error?0u:1u);
                selected_provider=&p.summary;
            }
            provider_guard=provider_rows==1&&provider_guard;
            if(f&&ff&&r.field.instruction<f->body->instructions.size()&&group_use(*ff,r.field.instruction)) {
                const auto& inst=f->body->instructions[r.field.instruction];
                if(inst.op==lowir::Opcode::Load)for(const auto& fixed:ff->stack_lifetime.fixed_frame_reads)
                    if(fixed.instruction==r.field.instruction&&fixed.slot==r.destination&&
                        fixed.offset==r.field.offset&&fixed.width==r.field.width&&fixed.depth==r.field.depth)read=true;
                for(const auto& arg:facts.call_argument_origins.arguments) {
                    if(arg.caller!=r.caller||(arg.callee!=r.callee&&arg.callee!=r.boolean_getter)||arg.ordinal||
                        arg.target_kind!=LowirCallTargetKind::defined_function||arg.unknown||
                        arg.origins.size()!=1||arg.origins[0].kind!=PointerOriginKind::slot||
                        arg.origins[0].id!=r.destination||arg.temp>=f->body->temps.size()||
                        arg.instruction>=f->body->instructions.size())continue;
                    const auto def=f->body->temps[arg.temp].def;
                    if(def>=f->body->instructions.size()||!group_use(*ff,def)||!group_use(*ff,arg.instruction))continue;
                    const auto& addr=f->body->instructions[def];
                    if(addr.op!=lowir::Opcode::Addr||!addr.ops[0].is(lowir::ValueKind::Slot)||
                        addr.ops[0].index!=r.destination||f->body->instructions[arg.instruction].op!=lowir::Opcode::Call)continue;
                    if(arg.callee==r.callee) {++calls;call=arg.instruction;continue;}
                    if(!observe_native_program_tag_owner_call(program,*f->body,r,arg,
                            ff->use_def_input,ff->use_def))continue;
                    ++tag_calls;tag_call=arg.instruction;
                }
            }
            const bool eligible=f&&ff&&read&&calls==1&&tag_calls==1&&provider_guard&&accessor_observed&&
                ff->cfg_stage.state==FactState::computed&&ff->cfg_stage.completed&&
                ff->dominance_stage.state==FactState::computed&&ff->dominance_stage.completed&&
                ff->use_def_stage.state==FactState::computed&&ff->use_def_stage.completed&&
                ff->eh_regions.markers.empty()&&ff->exception_flow.paths.empty()&&ff->exception_flow.issues.empty()&&
                ff->cleanup_exits.rows.empty()&&!ff->cleanup_exits.truncated;
            observations.push_back({f,ff,callee!=nullptr,read,accessor_observed,provider_guard,eligible,
                calls,tag_calls,call,tag_call,selected_provider,selected_tag});
        }
        NativeProgramGuardBatch guard_batch;
        bool shared=observations.size()==6;
        std::array<NativeProgramGuardRequest,6> requests{};
        for(unsigned i=0;shared&&i<6;++i) {
            const auto& row=observations[i];const auto& base=observations.front();
            if(!row.eligible||row.f!=base.f||row.ff!=base.ff||u.reads[i].caller!=u.reads.front().caller)shared=false;
            else requests[i]={u.reads[i],row.call,row.tag_call};
        }
        if(shared) {
            const auto& base=observations.front();const auto& ff=*base.ff;
            guard_batch=observe_native_program_guard_batch(*base.f->body,u.reads.front().caller,requests,
                ff.cfg,ff.dominance,ff.use_def_input,ff.use_def);
            // A refused identity batch has no graph; retain independent scalar
            // diagnostics rather than claim shared context or skip checks.
            if(!guard_batch.graph_builds)shared=false;
        }
        unsigned guard_builds=guard_batch.graph_builds,guard_checks=guard_batch.guard_checks,
            guard_reuses=guard_batch.reuses;
        for(size_t n=0;n<u.reads.size();++n) {
            const auto& r=u.reads[n];const auto& row=observations[n];
            const auto read=row.read,provider_guard=row.provider_guard,accessor_observed=row.accessor_observed;
            const auto calls=row.calls,tag_calls=row.tag_calls;const auto call=row.call,tag_call=row.tag_call;
            const auto* selected_provider=row.selected_provider;const auto* selected_tag=row.selected_tag;
            NativeProgramGuardEdge guard;
            if(shared)guard=guard_batch.rows[n];
            else if(row.eligible) {
                ++guard_builds;++guard_checks;const auto& ff=*row.ff;
                guard=observe_native_program_guard_edge(*row.f->body,r,call,tag_call,ff.cfg,ff.dominance,ff.use_def_input,ff.use_def);
            }else guard.error="unavailable-prerequisite";
            if(memory_rows<memory_input.size()&&guard.observed()&&selected_provider&&selected_tag) {
                memory_input[memory_rows]={r,call,tag_call};
                normal_context[memory_rows]={*selected_provider,*selected_tag,guard};
                ++memory_rows;
            }else memory_prerequisites=false;
            evaluated.reads.push_back({row.callee,read,accessor_observed,provider_guard,calls,tag_calls,call,tag_call,guard});
        }
        evaluated.guard_builds=guard_builds;evaluated.guard_checks=guard_checks;evaluated.guard_reuses=guard_reuses;
        NativeProgramNormalRegions normal;
        NativeProgramCallerMemory memory;
        if(!u.reads.empty()) {
            const auto* f=group_definition(program,u.reads.front().caller);
            const auto* ff=group_facts(facts,u.reads.front().caller);
            if(memory_prerequisites&&memory_rows==memory_input.size()&&f&&ff&&
                ff->pointer_origin_stage.state==FactState::computed&&ff->pointer_origin_stage.completed&&
                ff->stack_lifetime_stage.state==FactState::computed&&ff->stack_lifetime_stage.completed&&
                ff->stack_lifetime.unsupported.empty()&&ff->stack_lifetime.observations.empty()&&
                ff->stack_address_stores.empty()&&ff->memory_copies.empty())
                memory=observe_native_program_caller_memory(program,*f->body,memory_input,ff->cfg,
                    ff->use_def_input,ff->use_def,ff->pointer_origins);
            else memory.error="unavailable-prerequisite";
            normal=observe_native_program_normal_regions(memory,normal_context);
        }
        evaluated.memory=memory;evaluated.normal=normal;
        unsigned lexical_observed=0;
        std::array<bool,4> ordinals{},slots{};
        for(const auto& l:u.lexical_locals) {
            const bool observed=group_lexical_local(program,l,normal)&&!ordinals[l.ordinal]&&!slots[l.slot];
            if(observed){++lexical_observed;ordinals[l.ordinal]=true;slots[l.slot]=true;}
            evaluated.lexical.push_back(observed);
        }
        evaluated.lexical_observed=lexical_observed;
        NativeProgramReturnHandoff handoff;
        std::array<NativeProgramProviderClosure,3> closures{};
        // Ordered distinct real source provenance, no cross-unit semantic
        // pointer; provider/read facts here already refer to one Program.
        if(providers.size()==3&&u.providers.empty()&&sites[1-unit].providers.size()==3&&
           !sites[1-unit].source.empty()&&!u.source.empty()&&sites[1-unit].source!=u.source&&
           lexical_observed==4&&u.lexical_locals.size()==4) {
            for(unsigned i=0;i<closures.size();++i) {
                const auto& from=providers[i];auto& to=closures[i];
                to.site=*from.site;to.writes=from.summary;
                const auto* f=group_definition(program,to.site.symbol);
                if(!f||!to.writes.observed()||f->body->blocks.size()!=1||
                   to.site.source_temp>=f->body->temps.size())continue;
                const auto& b=*f->body;const auto load=b.temps[to.site.source_temp].def;
                const auto ret=b.blocks[0].last;
                to.lifetime_observed=match_expected_provider_lifetime(to.site,load,ret,b.instructions.size())&&
                    to.writes.returned==ret&&b.instructions[load].op==lowir::Opcode::Load&&
                    b.instructions[ret].op==lowir::Opcode::Return&&b.instructions[ret].type.is_void();
            }
            handoff=observe_native_program_return_handoff(memory,normal,closures,u.lexical_locals,slots);
        }
        const auto effect=observe_native_program_call_effects(handoff,normal,facts);
        NativeProgramClosedNoUnwind closed;
        if(handoff.observed()&&effect.observed())
            closed=observe_native_program_closed_no_unwind(program,facts,memory,normal,closures,u.lexical_locals);
        NativeProgramActiveInit active_init;
        NativeProgramScopedLifetimeSeal scoped_lifetime;
        if(include_seal&&effect.observed()) {
            if(out.seal.observed()){out.valid=false;return out;} // more than one exact caller
            out.seal=seal_native_program_caller_abi(program,normal,effect,facts);
            out.seal.formal_attempted=true;out.seal_attempted=true;
            out.seal.provider_machine=seal_native_program_provider_machine(closures,handoff,out.seal);
            out.seal.layout=seal_native_program_layout(sites[1-unit].provider_layout,layout_data[1-unit]);
            active_init=observe_native_program_active_init(program,normal,handoff,effect,out.seal,closed,closures,u.lexical_locals);
            scoped_lifetime=seal_native_program_scoped_lifetime(program,out.seal.caller,closed,active_init);
            out.seal.scoped_lifetime=scoped_lifetime;
        }
        evaluated.handoff=handoff;evaluated.effect=effect;evaluated.closed=closed;
        evaluated.active_init=active_init;evaluated.scoped_lifetime=scoped_lifetime;
    }
    return out;
}
bool group_sites_json(FactJsonSink& output,const lowir::Program& program,
        const LowirFacts& facts,const NativeProgramSites& sites,NativeProgramCallerAbiSeal* seal) {
    const auto evaluated=evaluate_group_sites(program,facts,sites,seal!=nullptr);
    if(!evaluated.valid)return false;
    if(seal&&evaluated.seal_attempted) {
        if(seal->observed())return false;
        *seal=evaluated.seal;
    }
    const auto& tags=evaluated.tags;const auto& layout_data=evaluated.layout_data;
    if(!write_report(output,",\"tagAccessors\":["))return false;
    for(size_t n=0;n<tags.size();++n) {
        const auto& tag=tags[n];const auto& s=tag.summary;
        if(n&&!write_report(output,','))return false;
        if(!write_report(output,"{\"symbol\":")||!id_or_null(output,tag.symbol)||
           !write_report(output,",\"observed\":",s.observed()?"true":"false",",\"failure\":"))return false;
        if(s.error) {if(!quote(output,s.error))return false;}
        else if(!write_report(output,"null"))return false;
        if(!write_report(output,",\"load\":")||!id_or_null(output,s.load)||
           !write_report(output,",\"return\":")||!id_or_null(output,s.returned)||
           !write_report(output,",\"coveredInstructions\":",s.covered_instructions,
               ",\"coveredUses\":",s.covered_uses,'}'))return false;
    }
    if(!write_report(output,"],\"sources\":["))return false;
    for(unsigned unit=0;unit<sites.size();++unit) {
        if(unit&&!write_report(output,','))return false;
        if(!quote(output,sites[unit].source))return false;
    }
    if(!write_report(output,"],\"siteObservations\":["))return false;
    for(unsigned unit=0;unit<sites.size();++unit) {
        if(unit&&!write_report(output,','))return false;
        if(!write_report(output,"{\"unit\":",unit,",\"providers\":["))return false;
        const auto& u=sites[unit];
        const auto& proof=evaluated.units[unit];
        for(size_t n=0;n<u.providers.size();++n) {
            if(n&&!write_report(output,','))return false;
            const auto& r=u.providers[n];const auto* f=group_definition(program,r.symbol);
            const auto* sig=f&&f->signature<program.signatures.size()?&program.signatures[f->signature]:nullptr;
            const auto* args=sig&&sig->parameter_count==2&&sig->first_parameter<program.parameters.size()&&
                sig->parameter_count<=program.parameters.size()-sig->first_parameter?program.parameters_of(*sig):nullptr;
            const auto& proved=proof.providers[n];
            const bool signature=proved.signature,stores=proved.stores;
            if(!write_report(output,"{\"symbol\":",r.symbol,",\"line\":",r.location.line,
                ",\"column\":",r.location.column,",\"parameterSlot\":",r.parameter,",\"sourceTemp\":",r.source_temp,
                ",\"error\":",r.error?"true":"false",",\"definition\":",f?"true":"false",
                ",\"signature\":"))return false;
            if(!id_or_null(output,f?f->signature:lowir::kNoId))return false;
            if(args) {
                if(!write_report(output,",\"abi\":{\"voidResult\":",sig->result.is_void()?"true":"false",
                    ",\"parameters\":",sig->parameter_count,",\"resultPass\":",unsigned(args[0].pass),
                    ",\"resultAlias\":",unsigned(args[0].alias),",\"resultPointerBytes\":",
                    args[0].type==program.pointer_type()?args[0].type.pointer_bytes():0,
                    ",\"resultObjectBytes\":",args[0].object_bytes,",\"valuePass\":",unsigned(args[1].pass),'}'))return false;
            }else if(!write_report(output,",\"abi\":null"))return false;
            if(!write_report(output,",\"exclusiveResultSignature\":",signature?"true":"false",
                ",\"storeInstructionsObserved\":",stores?"true":"false",",\"stores\":["))return false;
            for(unsigned j=0;j<r.count;++j) {
                if(j&&!write_report(output,','))return false;
                if(!group_field_json(output,r.stores[j]))return false;
            }
            if(!write_report(output,"]"))return false;
            const auto& summary=proved.summary;
            if(!write_report(output,",\"normalCompletion\":{\"observed\":",summary.observed()?"true":"false",
                ",\"failure\":"))return false;
            if(summary.error) {if(!quote(output,summary.error))return false;}
            else if(!write_report(output,"null"))return false;
            if(!write_report(output,",\"return\":")||!id_or_null(output,summary.returned)||
                !write_report(output,",\"coveredInstructions\":",summary.covered_instructions,
                 ",\"coveredUses\":",summary.covered_uses,",\"regions\":",summary.regions,"}}"))return false;
        }
        const auto& layout=u.provider_layout;
        const auto& data=layout_data[unit];
        if(!write_report(output,"],\"providerLayoutSource\":{\"sourceObserved\":",layout.observed()?"true":"false",
            ",\"sourceFailure\":"))return false;
        if(layout.error){if(!quote(output,layout.error))return false;}
        else if(!write_report(output,"null"))return false;
        if(!write_report(output,",\"symbol\":")||!id_or_null(output,layout.symbol)||
           !write_report(output,",\"line\":",layout.line,",\"column\":",layout.column,",\"queries\":",layout.queries,
           ",\"values\":["))return false;
        if(layout.observed())for(unsigned j=0;j<layout.values.size();++j) {
            if(j&&!write_report(output,','))return false;
            if(!write_report(output,layout.values[j]))return false;
        }
        if(!write_report(output,"],\"preoptObserved\":",data.observed()?"true":"false",",\"preoptFailure\":"))return false;
        if(data.error){if(!quote(output,data.error))return false;}
        else if(!write_report(output,"null"))return false;
        if(!write_report(output,",\"items\":",data.items,",\"bytes\":",data.bytes,",\"alignment\":",data.alignment,
            ",\"placedElfPending\":true,\"finalAdmission\":false},\"reads\":["))return false;
        for(size_t n=0;n<u.reads.size();++n) {
            if(n&&!write_report(output,','))return false;
            const auto& r=u.reads[n];const auto& row=proof.reads[n];
            const auto read=row.read,provider_guard=row.provider_guard,accessor_observed=row.accessor_observed;
            const auto calls=row.calls,tag_calls=row.tag_calls;const auto call=row.call,tag_call=row.tag_call;
            if(!write_report(output,"{\"caller\":",r.caller,",\"callee\":",r.callee,
                ",\"line\":",r.location.line,",\"column\":",r.location.column,
                ",\"destinationSlot\":",r.destination,",\"calleeDefinition\":",row.callee?"true":"false",
                ",\"fixedFrameReadObserved\":",read?"true":"false",
                ",\"matchingDirectDestinationCalls\":",calls,",\"call\":"))return false;
            if(!id_or_null(output,calls==1?call:lowir::kNoId)||!write_report(output,",\"field\":")||
                !group_field_json(output,r.field)||!write_report(output,",\"tagBinding\":{\"accessor\":")||
                !id_or_null(output,r.boolean_getter)||!write_report(output,",\"sourceGuard\":",r.guard_bit,
                    ",\"providerGuardMatches\":",provider_guard?"true":"false",
                    ",\"accessorObserved\":",accessor_observed?"true":"false",
                    ",\"matchingOwnerCalls\":",tag_calls,",\"call\":")||
                !id_or_null(output,tag_calls==1?tag_call:lowir::kNoId)||!write_report(output,"}"))return false;
            const auto& guard=row.guard;
            if(!write_report(output,",\"normalGuardEdge\":{\"observed\":",guard.observed()?"true":"false",",\"failure\":"))return false;
            if(guard.error) {if(!quote(output,guard.error))return false;}
            else if(!write_report(output,"null"))return false;
            if(!write_report(output,",\"branch\":")||!id_or_null(output,guard.branch)||
                !write_report(output,",\"compare\":")||!id_or_null(output,guard.compare)||
                !write_report(output,",\"from\":")||!id_or_null(output,guard.from)||
                !write_report(output,",\"continuation\":")||!id_or_null(output,guard.continuation)||
                !write_report(output,",\"readBlock\":")||!id_or_null(output,guard.read_block)||
                !write_report(output,",\"blocks\":",guard.blocks,",\"edges\":",guard.edges,"}}"))return false;
        }
        const auto guard_builds=proof.guard_builds,guard_checks=proof.guard_checks,guard_reuses=proof.guard_reuses;
        if(!write_report(output,"],\"guardGraphReuse\":{\"graphBuilds\":",guard_builds,
            ",\"guardChecks\":",guard_checks,",\"reuse\":",guard_reuses,'}'))return false;
        const auto& normal=proof.normal;const auto& memory=proof.memory;
        if(!u.reads.empty()) {
            if(!write_report(output,",\"callerMemory\":{\"observed\":",memory.observed()?"true":"false",",\"failure\":"))return false;
            if(memory.error){if(!quote(output,memory.error))return false;}
            else if(!write_report(output,"null"))return false;
            if(!write_report(output,",\"owners\":",memory.owners,",\"calls\":",memory.calls,",\"reads\":",memory.reads,
                ",\"pointerTemps\":",memory.pointer_temps,",\"addressRoots\":",memory.address_roots,
                ",\"indices\":",memory.indices,'}'))return false;
            if(!write_report(output,",\"normalRegions\":{\"observed\":",normal.observed()?"true":"false",",\"failure\":"))return false;
            if(normal.error){if(!quote(output,normal.error))return false;}
            else if(!write_report(output,"null"))return false;
            if(!write_report(output,",\"ownerCount\":",normal.owner_count,",\"regionCount\":",normal.region_count,
                ",\"tagCount\":",normal.tag_count,",\"readCount\":",normal.read_count,",\"owners\":["))return false;
            for(unsigned i=0;i<normal.owner_count;++i) {
                const auto& x=normal.owners[i];
                if(i&&!write_report(output,','))return false;
                if(!write_report(output,"{\"slot\":",x.slot,",\"provider\":",x.provider,",\"tagAccessor\":",x.tag_accessor,
                    ",\"providerCall\":",x.provider_call,",\"tagCall\":",x.tag_call,",\"providerReturn\":",x.provider_return,
                    ",\"tagLoad\":",x.tag_load,",\"guardBranch\":",x.guard_branch,",\"continuation\":",x.continuation,
                    ",\"tagBit\":",x.tag_bit,",\"writes\":["))return false;
                for(unsigned j=0;j<x.write_count;++j) {
                    if(j&&!write_report(output,','))return false;
                    if(!group_field_json(output,x.writes[j]))return false;
                }
                if(!write_report(output,"]}"))return false;
            }
            if(!write_report(output,"],\"reads\":["))return false;
            for(unsigned i=0;i<normal.read_count;++i) {
                const auto& x=normal.reads[i];
                if(i&&!write_report(output,','))return false;
                if(!write_report(output,"{\"slot\":",x.slot,",\"provider\":",x.provider,",\"providerStore\":",x.provider_store,
                    ",\"callerRead\":",x.caller_read,",\"providerCall\":",x.provider_call,",\"tagCall\":",x.tag_call,
                    ",\"branch\":",x.branch,",\"readBlock\":",x.read_block,",\"offset\":",x.offset,",\"width\":",x.width,'}'))return false;
            }
            if(!write_report(output,"]}"))return false;
        }
        const auto lexical_observed=proof.lexical_observed;
        if(!write_report(output,",\"lexicalLocals\":["))return false;
        for(size_t i=0;i<u.lexical_locals.size();++i) {
            if(i&&!write_report(output,','))return false;
            const auto& l=u.lexical_locals[i];
            const bool observed=proof.lexical[i];
            if(!write_report(output,"{\"caller\":",l.caller,",\"callee\":",l.callee,",\"slot\":",l.slot,
                ",\"ordinal\":",l.ordinal,",\"line\":",l.location.line,",\"column\":",l.location.column,
                ",\"sourceIdentity\":",l.source_identity?"true":"false",",\"destructorChecks\":",l.destructor_checks,
                ",\"destructorSymbols\":["))return false;
            for(unsigned j=0;j<3;++j) {
                if(j&&!write_report(output,','))return false;
                if(!id_or_null(output,l.destructor_symbols[j]))return false;
            }
            if(!write_report(output,"],\"startBlock\":")||!id_or_null(output,l.start_block)||
                !write_report(output,",\"startAfter\":")||!id_or_null(output,l.start_after)||
                !write_report(output,",\"endBlock\":")||!id_or_null(output,l.end_block)||
                !write_report(output,",\"last\":")||!id_or_null(output,l.last)||
                !write_report(output,",\"cleanupFirst\":",l.cleanup_first,",\"cleanupBefore\":",l.cleanup_before,
                    ",\"cleanupAfter\":",l.cleanup_after,",\"fullExpressionRegion\":",l.full_expression_region?"true":"false",
                    ",\"inert\":",l.inert?"true":"false",",\"destroyed\":",l.destroyed?"true":"false",
                    ",\"returnedLocal\":",l.returned_local?"true":"false",",\"staticOrReference\":",l.static_or_reference?"true":"false",
                    ",\"observed\":",observed?"true":"false",'}'))return false;
        }
        if(!write_report(output,"],\"lexicalObserved\":",lexical_observed,
            ",\"lexicalComplete\":",lexical_observed==4&&u.lexical_locals.size()==4?"true":"false"))return false;
        const auto& handoff=proof.handoff;
        if(!write_report(output,",\"normalHandoff\":{\"observed\":",handoff.observed()?"true":"false",",\"failure\":"))return false;
        if(handoff.error){if(!quote(output,handoff.error))return false;}
        else if(!write_report(output,"null"))return false;
        if(!write_report(output,",\"providerClosures\":",handoff.provider_closures,
            ",\"providerDestructorChecks\":",handoff.provider_destructors,",\"ownerCount\":",handoff.owners,
            ",\"callerDestructorChecks\":",handoff.caller_destructors,",\"regionCount\":",handoff.regions,
            ",\"readCount\":",handoff.reads,",\"owners\":["))return false;
        for(unsigned i=0;i<handoff.owners;++i) {
            if(i&&!write_report(output,','))return false;
            const auto& x=handoff.handoffs[i];
            if(!write_report(output,"{\"slot\":",x.slot,",\"ordinal\":",x.ordinal,",\"provider\":",x.provider,
                ",\"providerCall\":",x.call,",\"providerReturn\":",x.returned,",\"lastStore\":",x.last_store,
                ",\"regions\":",x.regions,",\"reads\":",x.reads,'}'))return false;
        }
        if(!write_report(output,"]}"))return false;
        const auto& effect=proof.effect;const auto& closed=proof.closed;
        if(!write_report(output,",\"closedNoUnwind\":{\"scopedNoUnwindObserved\":",
            closed.scopedNoUnwindObserved()?"true":"false",",\"failure\":"))return false;
        if(closed.error){if(!quote(output,closed.error))return false;}
        else if(!write_report(output,"null"))return false;
        if(!write_report(output,",\"definitions\":",closed.definitions,
            ",\"placedLowirInstructions\":",closed.placed_instructions,",\"directCalls\":",closed.direct_calls,
            ",\"providerDestructorChecks\":",closed.provider_destructors,
            ",\"callerDestructorChecks\":",closed.caller_destructors,
            ",\"initializationLifetimePending\":true,\"finalAdmission\":false}"))return false;
        const auto& active_init=proof.active_init;const auto& scoped_lifetime=proof.scoped_lifetime;
        if(!write_report(output,",\"activeInitializationOwnership\":{\"scopedActiveInitObserved\":",
            active_init.scopedInitializationOwnershipObserved()?"true":"false",",\"failure\":"))return false;
        if(active_init.error){if(!quote(output,active_init.error))return false;}
        else if(!write_report(output,"null"))return false;
        if(!write_report(output,",\"graphNodes\":",active_init.graph_nodes,",\"graphEdges\":",active_init.graph_edges,
            ",\"owners\":",active_init.owners,",\"initializedRegions\":",active_init.initialized_regions,
            ",\"tagReads\":",active_init.tag_reads,",\"guardEdges\":",active_init.guard_edges,
            ",\"payloadReads\":",active_init.payload_reads,",\"normalReturns\":",active_init.normal_returns,
            ",\"returnLiveOwners\":",active_init.return_live_owners,
            ",\"exceptionalLifetimePending\":true,\"finalAdmission\":false}"))return false;
        if(!write_report(output,",\"scopedClosedLifetime\":{\"observed\":",scoped_lifetime.observed()?"true":"false",
            ",\"failure\":"))return false;
        if(scoped_lifetime.error){if(!quote(output,scoped_lifetime.error))return false;}
        else if(!write_report(output,"null"))return false;
        if(!write_report(output,",\"caller\":")||!id_or_null(output,scoped_lifetime.caller)||
           !write_report(output,",\"generalReachableExceptionPending\":true,\"finalAdmission\":false}"))return false;
        if(!write_report(output,",\"normalCallEffectReconciliation\":{\"observed\":",effect.observed()?"true":"false",",\"failure\":"))return false;
        if(effect.error){if(!quote(output,effect.error))return false;}
        else if(!write_report(output,"null"))return false;
        if(!write_report(output,",\"definitions\":",effect.definitions,",\"leafDefinitions\":",effect.leaf_definitions,
            ",\"calls\":",effect.calls,",\"localMayUnwind\":",effect.local_may_unwind,
            ",\"localExceptionSites\":",effect.local_exception_sites,",\"projectedNoUnwind\":",effect.projected_no_unwind,
            ",\"unknownDeclarations\":",effect.unknown_declarations,",\"withoutLocalHandlers\":",effect.without_local_handlers,
            ",\"rows\":["))return false;
        for(unsigned i=0;i<effect.calls;++i) {
            if(i&&!write_report(output,','))return false;
            const auto& x=effect.rows[i];
            if(!write_report(output,"{\"slot\":",x.slot,",\"callee\":",x.callee,",\"call\":",x.call,
                ",\"provider\":",x.provider?"true":"false",",\"localMayUnwind\":",x.local_may_unwind?"true":"false",
                ",\"projectedMayUnwind\":",x.projected_may_unwind?"true":"false",
                ",\"unknownDeclaration\":",x.unknown_declaration?"true":"false",'}'))return false;
        }
        if(!write_report(output,"]}}"))return false;
    }
    return write_report(output,']');
}
bool render_facts_json(FactJsonSink& output,const LowirFacts& facts,const std::string& input_name,
    const lowir::Program* program=nullptr,const NativeProgramSites* sites=nullptr,
    NativeProgramCallerAbiSeal* seal=nullptr) {
    { if(!write_report(output, sites?"{\"schema\":\"cxc.lowir-program-facts.v1\",\"stage\":\"preopt-program-facts\",\"factsSchema\":\"cxc.lowir-facts.v1\",\"ok\":":"{\"schema\":\"cxc.gpu-stage.v1\",\"stage\":\"lowir-facts\",\"factsSchema\":\"cxc.lowir-facts.v1\",\"ok\":", (facts.ok?"true":"false"), ",\"complete\":", (facts.complete?"true":"false"), ",\"optimizationChanged\":false,\"loweringDevice\":\"cpu\",\"requested\":")) return false; }
    { if(!quote(output,device_name(facts.requested))) return false; } { if(!write_report(output, ",\"target\":")) return false; } { if(!quote(output,target_model::spelling(facts.target))) return false; }
    if(sites) {
        if(!program||!group_sites_json(output,*program,facts,*sites,seal))return false;
    }else { if(!write_report(output, ",\"input\":")||!quote(output,input_name))return false; }
    { if(!write_report(output, ",\"callGraph\":{\"functions\":")) return false; }{ if(!numbers(output,facts.call_graph.functions)) return false; }
    { if(!write_report(output, ",\"edges\":[")) return false; }
    for(std::size_t i=0;i<facts.call_graph.edges.size();++i){
        if(i){ if(!write_report(output, ',')) return false; }const auto& edge=facts.call_graph.edges[i];
        { if(!write_report(output, "{\"caller\":", edge.caller, ",\"callee\":")) return false; }{ if(!id_or_null(output,edge.callee)) return false; }
        { if(!write_report(output, ",\"instruction\":", edge.instruction, ",\"targetKind\":", unsigned(edge.target_kind), ",\"recursive\":", (i<facts.call_graph.recursive_edges.size()&&facts.call_graph.recursive_edges[i]?"true":"false"), '}')) return false; }
    }
    { if(!write_report(output, "],\"components\":[")) return false; }
    for(std::size_t i=0;i<facts.call_graph.components.size();++i){
        if(i){ if(!write_report(output, ',')) return false; }const auto& c=facts.call_graph.components[i];
        { if(!write_report(output, "{\"recursive\":", (c.kind==LowirCallComponentKind::recursive?"true":"false"), ",\"functions\":")) return false; }{ if(!numbers(output,c.functions)) return false; }{ if(!write_report(output, '}')) return false; }
    }
    const auto& propagated=facts.interprocedural_effects;
    { if(!write_report(output, "]},\"callArgumentOrigins\":{\"arguments\":[")) return false; }
    for(std::size_t j=0;j<facts.call_argument_origins.arguments.size();++j) {
        if(j){ if(!write_report(output, ',')) return false; }
        const auto& row=facts.call_argument_origins.arguments[j];
        { if(!write_report(output, "{\"caller\":")) return false; }{ if(!id_or_null(output,row.caller)) return false; }
        { if(!write_report(output, ",\"callee\":")) return false; }{ if(!id_or_null(output,row.callee)) return false; }
        { if(!write_report(output, ",\"instruction\":", row.instruction, ",\"ordinal\":", row.ordinal, ",\"targetKind\":", unsigned(row.target_kind), ",\"kind\":", unsigned(row.kind), ",\"temporary\":")) return false; }{ if(!id_or_null(output,row.temp)) return false; }
        { if(!write_report(output, ",\"unknown\":", (row.unknown?"true":"false"), ",\"line\":", row.location.line, ",\"column\":", row.location.column, ",\"origins\":[")) return false; }
        for(std::size_t q=0;q<row.origins.size();++q) {
            if(q){ if(!write_report(output, ',')) return false; }const auto& origin=row.origins[q];
            { if(!write_report(output, "{\"kind\":", unsigned(origin.kind), ",\"id\":")) return false; }{ if(!id_or_null(output,origin.id)) return false; }{ if(!write_report(output, '}')) return false; }
        }
        { if(!write_report(output, "]}")) return false; }
    }
    { if(!write_report(output, "],\"issues\":[")) return false; }
    for(std::size_t j=0;j<facts.call_argument_origins.issues.size();++j) {
        if(j){ if(!write_report(output, ',')) return false; }
        const auto& row=facts.call_argument_origins.issues[j];
        { if(!write_report(output, "{\"caller\":")) return false; }{ if(!id_or_null(output,row.caller)) return false; }
        { if(!write_report(output, ",\"callee\":")) return false; }{ if(!id_or_null(output,row.callee)) return false; }
        { if(!write_report(output, ",\"instruction\":", row.instruction, ",\"issue\":", unsigned(row.issue), '}')) return false; }
    }
    { if(!write_report(output, "]},\"callEffectCoverage\":[")) return false; }
    for(std::size_t i=0;i<facts.call_effect_coverage.calls.size();++i) {
        if(i){ if(!write_report(output, ',')) return false; }
        const auto& row=facts.call_effect_coverage.calls[i];
        { if(!write_report(output, "{\"caller\":")) return false; }{ if(!id_or_null(output,row.coverage.caller)) return false; }
        { if(!write_report(output, ",\"callee\":")) return false; }{ if(!id_or_null(output,row.coverage.callee)) return false; }
        { if(!write_report(output, ",\"instruction\":", row.coverage.instruction, ",\"usesSummary\":", (row.uses_propagated_effects?"true":"false"), ",\"bodyCoverageComplete\":", (row.body_coverage_complete?"true":"false"), ",\"allBoundariesPresent\":", (row.all_nonlocal_boundaries_present?"true":"false"), ",\"mayRead\":", (row.may_read?"true":"false"), ",\"mayWrite\":", (row.may_write?"true":"false"), ",\"mayUnwind\":", (row.may_unwind?"true":"false"), '}')) return false; }
    }
    { if(!write_report(output, "],\"directCallConstants\":[")) return false; }
    for(std::size_t i=0;i<facts.direct_call_constants.arguments.size();++i) {
        if(i){ if(!write_report(output, ',')) return false; }
        const auto& row=facts.direct_call_constants.arguments[i];
        { if(!write_report(output, "{\"caller\":")) return false; }{ if(!id_or_null(output,row.caller)) return false; }
        { if(!write_report(output, ",\"callee\":")) return false; }{ if(!id_or_null(output,row.callee)) return false; }
        { if(!write_report(output, ",\"instruction\":", row.instruction, ",\"ordinal\":", row.ordinal, ",\"state\":", unsigned(row.fact.state), ",\"temporary\":")) return false; }
        { if(!id_or_null(output,row.temp)) return false; }
        if(row.fact.value){ if(!write_report(output, ",\"value\":", *row.fact.value)) return false; }
        { if(!write_report(output, '}')) return false; }
    }
    { if(!write_report(output, "],\"directReturnAliases\":[")) return false; }
    for(std::size_t i=0;i<facts.direct_return_aliases.size();++i) {
        if(i){ if(!write_report(output, ',')) return false; }
        const auto& row=facts.direct_return_aliases[i];
        { if(!write_report(output, "{\"caller\":")) return false; }{ if(!id_or_null(output,row.caller)) return false; }
        { if(!write_report(output, ",\"callee\":")) return false; }{ if(!id_or_null(output,row.callee)) return false; }
        { if(!write_report(output, ",\"instruction\":", row.instruction, ",\"evidence\":[")) return false; }
        for(std::size_t j=0;j<row.evidence.size();++j) {
            if(j){ if(!write_report(output, ',')) return false; }
            const auto& item=row.evidence[j];
            { if(!write_report(output, "{\"kind\":", unsigned(item.kind), ",\"id\":")) return false; }
            { if(!id_or_null(output,item.id)) return false; }
            { if(!write_report(output, ",\"returnInstruction\":")) return false; }{ if(!id_or_null(output,item.return_instruction)) return false; }
            { if(!write_report(output, ",\"parameter\":")) return false; }{ if(!id_or_null(output,item.parameter)) return false; }
            if(item.kind==DirectReturnAliasKind::caller_origin) {
                { if(!write_report(output, ",\"callerOrigin\":{\"kind\":", unsigned(item.caller_origin.kind), ",\"id\":")) return false; }
                { if(!id_or_null(output,item.caller_origin.id)) return false; }{ if(!write_report(output, '}')) return false; }
            }
            { if(!write_report(output, '}')) return false; }
        }
        { if(!write_report(output, "]}")) return false; }
    }
    { if(!write_report(output, "],\"unwindCalls\":[")) return false; }
    for(std::size_t i=0;i<facts.unwind_calls.calls.size();++i) {
        if(i){ if(!write_report(output, ',')) return false; }
        const auto& row=facts.unwind_calls.calls[i];
        { if(!write_report(output, "{\"caller\":")) return false; }{ if(!id_or_null(output,row.edge.caller)) return false; }
        { if(!write_report(output, ",\"callee\":")) return false; }{ if(!id_or_null(output,row.edge.callee)) return false; }
        { if(!write_report(output, ",\"instruction\":", row.edge.instruction, ",\"boundary\":", unsigned(row.boundary), ",\"conflictingDeclarations\":", (row.conflicting_declarations?"true":"false"), ",\"effectCoverage\":", (row.has_effect_coverage?"true":"false"), ",\"localFacts\":", (row.has_local_facts?"true":"false"), ",\"localExitsTruncated\":", (row.local_exits_truncated?"true":"false"), ",\"cleanupExits\":[")) return false; }
        bool first=true;
        for(const auto& handler:row.handlers)for(const auto& exit:handler.exits) {
            if(!first){ if(!write_report(output, ',')) return false; }first=false;
            { if(!write_report(output, "{\"origin\":")) return false; }{ if(!id_or_null(output,exit.origin)) return false; }
            { if(!write_report(output, ",\"handler\":")) return false; }{ if(!id_or_null(output,exit.handler)) return false; }
            { if(!write_report(output, ",\"exit\":")) return false; }{ if(!id_or_null(output,exit.exit)) return false; }
            { if(!write_report(output, ",\"kind\":", unsigned(exit.kind), '}')) return false; }
        }
        { if(!write_report(output, "]}")) return false; }
    }
    { if(!write_report(output, "],\"interproceduralEffects\":{\"scope\":\"program-local-direct-definitions\",", "\"identity\":\"lowir-symbol-id\",\"propagation\":\"scc-definition-closure\",", "\"instructionScope\":\"all-laid-out-blocks\",\"executionDevice\":\"cpu\",\"optimizationChanged\":false,", "\"bodyCoverageComplete\":", (propagated.body_coverage_complete?"true":"false"), ",\"allNonlocalCallsHaveBoundary\":", (propagated.all_nonlocal_boundaries_present?"true":"false"), ",\"unavailableDefinitions\":")) return false; }{ if(!numbers(output,propagated.unavailable_definitions)) return false; }
    { if(!write_report(output, ",\"functions\":[")) return false; }
    for(std::size_t i=0;i<propagated.functions.size();++i) {
        if(i) { if(!write_report(output, ',')) return false; }
        const auto& function=propagated.functions[i];
        { if(!write_report(output, "{\"symbol\":", function.symbol, ",\"scc\":")) return false; }
        if(function.component==static_cast<std::size_t>(-1)) { if(!write_report(output, "null")) return false; } else { if(!write_report(output, function.component)) return false; }
        { if(!write_report(output, ",\"recursive\":", (function.recursive?"true":"false"), ",\"reachesRecursion\":", (function.reaches_recursion?"true":"false"), ",\"localSummaryAvailable\":", (function.local_summary_available?"true":"false"), ",\"bodyCoverageComplete\":", (function.body_coverage_complete?"true":"false"), ",\"allNonlocalCallsHaveBoundary\":", (function.all_nonlocal_boundaries_present?"true":"false"), ",\"reachableDefinitions\":")) return false; }{ if(!numbers(output,function.reachable_definitions)) return false; }
        { if(!write_report(output, ",\"uncoveredCalls\":")) return false; }{ if(!numbers(output,function.uncovered_calls)) return false; }
        { if(!write_report(output, ",\"localCounts\":")) return false; }{ if(!effect_counts_json(output,function.local)) return false; }
        { if(!write_report(output, ",\"intrinsic\":")) return false; }{ if(!effect_domain_json(output,function.intrinsic)) return false; }
        { if(!write_report(output, ",\"effects\":")) return false; }{ if(!effect_domain_json(output,function.propagated)) return false; }{ if(!write_report(output, '}')) return false; }
    }
    { if(!write_report(output, "],\"calls\":[")) return false; }
    for(std::size_t i=0;i<propagated.calls.size();++i) {
        if(i) { if(!write_report(output, ',')) return false; }
        const auto& call=propagated.calls[i];
        { if(!write_report(output, "{\"caller\":", call.caller, ",\"callee\":")) return false; }{ if(!id_or_null(output,call.callee)) return false; }
        { if(!write_report(output, ",\"instruction\":", call.instruction, ",\"targetKind\":")) return false; }{ if(!quote(output,effect_call_kind(call.target_kind))) return false; }
        { if(!write_report(output, ",\"boundaryPresent\":", (call.boundary_present?"true":"false"), ",\"usesLocalSummary\":", (call.uses_local_summary?"true":"false"), ",\"unavailableDefinition\":", (call.unavailable_definition?"true":"false"), ",\"mayReadNonlocalMemory\":", (call.may_read?"true":"false"), ",\"mayWriteNonlocalMemory\":", (call.may_write?"true":"false"), ",\"mayUnwind\":", (call.may_unwind?"true":"false"), ",\"declaredNoReturn\":", (call.declared_noreturn?"true":"false"), ",\"location\":{\"file\":")) return false; }{ if(!quote(output,call.source_file)) return false; }
        { if(!write_report(output, ",\"line\":", call.location.line, ",\"column\":", call.location.column, ",\"columnUnit\":\"byte\"}}")) return false; }
    }
    { if(!write_report(output, "]},\"functions\":[")) return false; }
    for(std::size_t n=0;n<facts.functions.size();++n) {
        if(n) { if(!write_report(output, ',')) return false; }
        const auto& f=facts.functions[n];
        { if(!write_report(output, "{\"symbol\":", f.symbol, ",\"name\":")) return false; } { if(!quote(output,f.name)) return false; } { if(!write_report(output, ",\"objectName\":")) return false; } { if(!quote(output,f.object_name)) return false; }
        { if(!write_report(output, ",\"signature\":")) return false; } { if(!id_or_null(output,f.signature)) return false; }
        { if(!write_report(output, ",\"location\":{\"file\":")) return false; } { if(!quote(output,f.source_file)) return false; } { if(!write_report(output, ",\"line\":", f.location.line, ",\"column\":", f.location.column, "},\"cfg\":{")) return false; }
        { if(!stage_fields(output,f.cfg_stage)) return false; } { if(!write_report(output, ",\"entry\":")) return false; } { if(!id_or_null(output,f.cfg.entry)) return false; }
        { if(!write_report(output, ",\"blockIds\":")) return false; } { if(!numbers(output,f.cfg.block_ids)) return false; } { if(!write_report(output, ",\"predecessorOffsets\":")) return false; } { if(!numbers(output,f.cfg.predecessor_offsets)) return false; }
        { if(!write_report(output, ",\"predecessors\":")) return false; } { if(!numbers(output,f.cfg.predecessors)) return false; } { if(!write_report(output, ",\"reachable\":")) return false; } { if(!numbers(output,f.reachability.reachable)) return false; }
        { if(!write_report(output, ",\"rounds\":", f.reachability.rounds, "},\"unreachableSource\":[")) return false; }
        for(std::size_t i=0;i<f.unreachable_source.size();++i) {
            if(i) { if(!write_report(output, ',')) return false; }
            const auto& item=f.unreachable_source[i];
            { if(!write_report(output, "{\"block\":", item.block, ",\"instruction\":", item.instruction, ",\"fileId\":", item.location.file, ",\"line\":", item.location.line, ",\"column\":", item.location.column, ",\"source\":")) return false; }
            { if(!quote(output,item.source_file)) return false; }
            { if(!write_report(output, ",\"columnUnit\":\"byte\",\"unreachable\":true}")) return false; }
        }
        { if(!write_report(output, "],\"dominators\":{")) return false; }
        { if(!stage_fields(output,f.dominance_stage)) return false; }
        { if(!write_report(output, ",\"rows\":[")) return false; }
        for(std::size_t j=0;j<f.dominance.dominators.size();++j) {
            if(j) { if(!write_report(output, ',')) return false; }
            { if(!numbers(output,f.dominance.dominators[j])) return false; }
        }
        { if(!write_report(output, "],\"immediate\":[")) return false; }
        for(std::size_t j=0;j<f.dominance.immediate_dominator.size();++j) {
            if(j) { if(!write_report(output, ',')) return false; }
            { if(!id_or_null(output,f.dominance.immediate_dominator[j])) return false; }
        }
        { if(!write_report(output, "]},\"loopPlanning\":{")) return false; }
        { if(!stage_fields(output,f.loop_stage)) return false; }
        { if(!write_report(output, ",\"loops\":[")) return false; }
        for(std::size_t j=0;j<f.loops.loops.size();++j) {
            if(j){ if(!write_report(output, ',')) return false; }
            const auto& loop=f.loops.loops[j];
            { if(!write_report(output, "{\"header\":", loop.header, ",\"latches\":")) return false; }{ if(!numbers(output,loop.latches)) return false; }
            { if(!write_report(output, ",\"members\":")) return false; }{ if(!numbers(output,loop.members)) return false; }
            { if(!write_report(output, ",\"parent\":")) return false; }{ if(!id_or_null(output,loop.parent)) return false; }
            { if(!write_report(output, ",\"children\":")) return false; }{ if(!numbers(output,loop.children)) return false; }
            { if(!write_report(output, ",\"exits\":[")) return false; }
            for(std::size_t k=0;k<loop.exits.size();++k) {
                if(k){ if(!write_report(output, ',')) return false; }
                { if(!write_report(output, "{\"from\":", loop.exits[k].from, ",\"to\":", loop.exits[k].to, '}')) return false; }
            }
            { if(!write_report(output, "]}")) return false; }
        }
        { if(!write_report(output, "],\"irreducible\":[")) return false; }
        for(std::size_t j=0;j<f.loops.irreducible_regions.size();++j) {
            if(j){ if(!write_report(output, ',')) return false; }
            const auto& region=f.loops.irreducible_regions[j];
            { if(!write_report(output, "{\"members\":")) return false; }{ if(!numbers(output,region.members)) return false; }
            { if(!write_report(output, ",\"entries\":")) return false; }{ if(!numbers(output,region.entries)) return false; }{ if(!write_report(output, '}')) return false; }
        }
        { if(!write_report(output, "]},\"phiTransfers\":{")) return false; }
        { if(!stage_fields(output,f.phi_stage)) return false; }
        { if(!write_report(output, ",\"edges\":[")) return false; }
        for(std::size_t j=0;j<f.phi_edges.edges.size();++j) {
            if(j){ if(!write_report(output, ',')) return false; }
            const auto& edge=f.phi_edges.edges[j];
            { if(!write_report(output, "{\"predecessor\":", edge.predecessor, ",\"successor\":", edge.successor, ",\"critical\":", (edge.critical?"true":"false"), ",\"transfers\":[")) return false; }
            for(std::size_t k=0;k<edge.transfers.size();++k) {
                if(k){ if(!write_report(output, ',')) return false; }
                const auto& transfer=edge.transfers[k];
                { if(!write_report(output, "{\"destination\":", transfer.destination, ",\"sourceKind\":", static_cast<unsigned>(transfer.source.kind), ",\"sourceIndex\":", transfer.source.index, '}')) return false; }
            }
            { if(!write_report(output, "]}")) return false; }
        }
        { if(!write_report(output, "]},\"postdominance\":{")) return false; }
        { if(!stage_fields(output,f.postdominance_stage)) return false; }
        { if(!write_report(output, ",\"virtualExit\":", f.postdominance.virtual_exit, ",\"blocks\":[")) return false; }
        for (std::size_t j=0; j<f.postdominance.status.size(); ++j) {
            if(j){ if(!write_report(output, ',')) return false; }
            { if(!write_report(output, "{\"dense\":", j, ",\"block\":", f.cfg.block_ids[j], ",\"status\":", static_cast<unsigned>(f.postdominance.status[j]), ",\"immediate\":", f.postdominance.immediate_post_dominator[j], ",\"postdominators\":")) return false; }
            { if(!numbers(output,f.postdominance.post_dominators[j])) return false; } { if(!write_report(output, '}')) return false; }
        }
        { if(!write_report(output, "]},\"controlDependence\":{")) return false; }
        { if(!stage_fields(output,f.control_dependence_stage)) return false; }
        { if(!write_report(output, ",\"edges\":[")) return false; }
        for(std::size_t j=0;j<f.control_dependence.edges.size();++j){
            if(j){ if(!write_report(output, ',')) return false; }
            const auto& e=f.control_dependence.edges[j];
            { if(!write_report(output, "{\"controller\":", e.controller, ",\"successor\":", e.successor, ",\"dependent\":", e.dependent, '}')) return false; }
        }
        { if(!write_report(output, "]},\"liveness\":{")) return false; }
        { if(!stage_fields(output,f.liveness_stage)) return false; }
        { if(!write_report(output, ",\"rounds\":", f.liveness.rounds, ",\"blocks\":[")) return false; }
        for (std::size_t j=0; j<f.liveness.block_ids.size(); ++j) {
            if (j) { if(!write_report(output, ',')) return false; }
            { if(!write_report(output, "{\"block\":", f.liveness.block_ids[j], ",\"liveIn\":")) return false; }
            { if(!numbers(output,f.liveness.live_in[j])) return false; }
            { if(!write_report(output, ",\"liveOut\":")) return false; } { if(!numbers(output,f.liveness.live_out[j])) return false; } { if(!write_report(output, '}')) return false; }
        }
        { if(!write_report(output, "]},\"reachingDefinitions\":{")) return false; }
        { if(!stage_fields(output,f.reaching_definition_stage)) return false; }
        { if(!write_report(output, ",\"rounds\":", f.reaching_definitions.rounds, ",\"loads\":[")) return false; }
        for(std::size_t j=0;j<f.reaching_definitions.loads.size();++j) {
            if(j) { if(!write_report(output, ',')) return false; }
            const auto& load=f.reaching_definitions.loads[j];
            { if(!write_report(output, "{\"slot\":", load.slot, ",\"instruction\":", load.instruction, ",\"definitions\":")) return false; }
            { if(!numbers(output,load.definitions)) return false; }{ if(!write_report(output, '}')) return false; }
        }
        { if(!write_report(output, "]},\"registerIntervals\":{")) return false; }
        { if(!stage_fields(output,f.interval_stage)) return false; }
        { if(!write_report(output, ",\"values\":[")) return false; }
        for(std::size_t j=0;j<f.intervals.intervals.size();++j){
            if(j){ if(!write_report(output, ',')) return false; }
            const auto& v=f.intervals.intervals[j];
            { if(!write_report(output, "{\"temporary\":", v.value, ",\"class\":", static_cast<unsigned>(v.type), ",\"first\":", v.first, ",\"last\":", v.last, ",\"crossesBlock\":", (v.crosses_block?"true":"false"), ",\"parameter\":", (v.parameter?"true":"false"), '}')) return false; }
        }
        { if(!write_report(output, "]},\"constantPropagation\":{")) return false; }
        { if(!stage_fields(output,f.constprop_stage)) return false; }
        { if(!write_report(output, ",\"rounds\":", f.constprop.rounds, ",\"foldBatches\":", f.constprop.fold_batches, ",\"converged\":", (f.constprop.converged?"true":"false"), ",\"temps\":[")) return false; }
        for(std::size_t j=0;j<f.constprop.temps.size();++j) {
            if(j) { if(!write_report(output, ',')) return false; }
            const auto& fact=f.constprop.temps[j];
            const char* name=fact.state==ConstState::known?"known":fact.state==ConstState::unsupported?"unsupported":
                fact.state==ConstState::invalid?"invalid":fact.state==ConstState::overflow?"overflow":"unknown";
            { if(!write_report(output, "{\"temp\":", j, ",\"state\":")) return false; } { if(!quote(output,name)) return false; }
            { if(!write_report(output, ",\"value\":")) return false; } if(fact.value) { if(!write_report(output, *fact.value)) return false; } else { if(!write_report(output, "null")) return false; }
            { if(!write_report(output, '}')) return false; }
        }
        { if(!write_report(output, "]},\"pointerNullness\":{")) return false; }
        { if(!stage_fields(output,f.nullness_stage)) return false; }
        { if(!write_report(output, ",\"rounds\":", f.nullness.rounds, ",\"rows\":[")) return false; }
        for(std::size_t j=0;j<f.nullness.rows.size();++j){
            if(j){ if(!write_report(output, ',')) return false; }
            const auto& r=f.nullness.rows[j];
            { if(!write_report(output, "{\"temporary\":", r.temp, ",\"state\":", static_cast<unsigned>(r.state), '}')) return false; }
        }
        { if(!write_report(output, "],\"dereferences\":[")) return false; }
        for(std::size_t j=0;j<f.nullness.dereferences.size();++j){
            if(j){ if(!write_report(output, ',')) return false; }
            const auto& r=f.nullness.dereferences[j];
            { if(!write_report(output, "{\"instruction\":", r.instruction, ",\"temporary\":", r.address_temp, ",\"state\":", static_cast<unsigned>(r.state), ",\"line\":", r.location.line, ",\"column\":", r.location.column, '}')) return false; }
        }
        { if(!write_report(output, "]},\"localMemoryRanges\":[")) return false; }
        for(std::size_t j=0;j<f.memory_ranges.size();++j){
            if(j){ if(!write_report(output, ',')) return false; }
            const auto& r=f.memory_ranges[j];
            { if(!write_report(output, "{\"instruction\":", r.instruction, ",\"temporary\":", r.address_temp, ",\"access\":", static_cast<unsigned>(r.access), ",\"status\":", static_cast<unsigned>(r.status), ",\"slot\":", r.slot_id, ",\"offset\":", r.byte_offset, ",\"width\":", r.access_width_bytes, ",\"slotBytes\":", r.slot_size_bytes, '}')) return false; }
        }
        { if(!write_report(output, "],\"instructionLocations\":[")) return false; }
        for(std::size_t j=0;j<f.instruction_sources.size();++j) {
            if(j){ if(!write_report(output, ',')) return false; }
            const auto& row=f.instruction_sources[j];
            { if(!write_report(output, "{\"instruction\":", row.instruction, ",\"source\":")) return false; }{ if(!quote(output,row.source_file)) return false; }
            { if(!write_report(output, ",\"line\":", row.location.line, ",\"column\":", row.location.column, ",\"columnUnit\":\"byte\"}")) return false; }
        }
        { if(!write_report(output, "],\"adjacentSlotOverlaps\":{\"skipped\":", f.slot_overlaps.skipped, ",\"truncated\":", (f.slot_overlaps.truncated?"true":"false"), ",\"pairs\":[")) return false; }
        for(std::size_t j=0;j<f.slot_overlaps.pairs.size();++j) {
            if(j){ if(!write_report(output, ',')) return false; }
            const auto& p=f.slot_overlaps.pairs[j];
            { if(!write_report(output, "{\"slot\":", p.slot_id, ",\"first\":", p.first, ",\"second\":", p.second, ",\"relation\":", unsigned(p.relation), '}')) return false; }
        }
        { if(!write_report(output, "]},\"localStoreLiveness\":{\"scope\":\"direct-local-within-block\",\"stores\":[")) return false; }
        for(std::size_t j=0;j<f.local_store_liveness.stores.size();++j) {
            if(j){ if(!write_report(output, ',')) return false; }
            const auto& store=f.local_store_liveness.stores[j];
            { if(!write_report(output, "{\"instruction\":")) return false; }{ if(!id_or_null(output,store.store)) return false; }
            { if(!write_report(output, ",\"overwrittenBy\":")) return false; }{ if(!id_or_null(output,store.overwritten_by)) return false; }
            { if(!write_report(output, '}')) return false; }
        }
        { if(!write_report(output, "],\"unsupported\":")) return false; }{ if(!numbers(output,f.local_store_liveness.unsupported)) return false; }
        { if(!write_report(output, "},\"localAliasPairs\":{\"truncated\":", (f.alias_pairs.truncated?"true":"false"), ",\"rows\":[")) return false; }
        for(std::size_t j=0;j<f.alias_pairs.rows.size();++j){if(j){ if(!write_report(output, ',')) return false; }const auto& r=f.alias_pairs.rows[j];
            { if(!write_report(output, "{\"first\":", r.first, ",\"second\":", r.second, ",\"relation\":", unsigned(r.relation), '}')) return false; }}
        { if(!write_report(output, "]},\"returnPointerOrigins\":[")) return false; }
        for(std::size_t j=0;j<f.return_origins.size();++j) {
            if(j){ if(!write_report(output, ',')) return false; }
            const auto& r=f.return_origins[j];
            { if(!write_report(output, "{\"instruction\":", r.instruction, ",\"block\":", r.block, ",\"temporary\":", r.value_temp, ",\"line\":", r.location.line, ",\"column\":", r.location.column, ",\"evidence\":[")) return false; }
            for(std::size_t q=0;q<r.evidence.size();++q) {
                if(q){ if(!write_report(output, ',')) return false; }const auto& e=r.evidence[q];
                { if(!write_report(output, "{\"kind\":", unsigned(e.kind), ",\"id\":")) return false; }{ if(!id_or_null(output,e.id)) return false; }{ if(!write_report(output, '}')) return false; }
            }
            { if(!write_report(output, "]}")) return false; }
        }
        { if(!write_report(output, "],\"stackAddressStores\":[")) return false; }
        for(std::size_t j=0;j<f.stack_address_stores.size();++j) {
            if(j){ if(!write_report(output, ',')) return false; }
            const auto& row=f.stack_address_stores[j];
            { if(!write_report(output, "{\"instruction\":", row.instruction, ",\"slot\":", row.slot, ",\"valueTemp\":")) return false; }{ if(!id_or_null(output,row.value_temp)) return false; }
            { if(!write_report(output, ",\"addressTemp\":")) return false; }{ if(!id_or_null(output,row.address_temp)) return false; }
            { if(!write_report(output, ",\"destination\":", unsigned(row.destination), ",\"symbol\":")) return false; }
            { if(!id_or_null(output,row.symbol)) return false; }
            { if(!write_report(output, ",\"definiteSlotOrigin\":", (row.definite_slot_origin?"true":"false"), ",\"line\":", row.location.line, ",\"column\":", row.location.column, '}')) return false; }
        }
        { if(!write_report(output, "],\"branchIndexBounds\":[")) return false; }
        for(std::size_t j=0;j<f.branch_index_bounds.size();++j) {
            if(j){ if(!write_report(output, ',')) return false; }
            const auto& row=f.branch_index_bounds[j];
            { if(!write_report(output, "{\"instruction\":", row.index.instruction, ",\"slot\":", row.index.slot, ",\"branch\":", row.branch, ",\"comparison\":", row.comparison, ",\"destination\":", row.destination, ",\"temporary\":", row.subject, ",\"trueEdge\":", (row.true_edge?"true":"false"), ",\"contradictory\":", (row.contradictory?"true":"false"), ",\"minimumOffset\":", row.index.minimum_offset, ",\"maximumOffset\":", row.index.maximum_offset, ",\"slotBytes\":", row.index.slot_bytes, ",\"status\":", unsigned(row.index.status), '}')) return false; }
        }
        { if(!write_report(output, "],\"phiEdgeRanges\":[")) return false; }
        for(std::size_t j=0;j<f.phi_edge_ranges.size();++j) {
            if(j){ if(!write_report(output, ',')) return false; }
            const auto& row=f.phi_edge_ranges[j];
            { if(!write_report(output, "{\"phi\":", row.incoming.phi, ",\"predecessor\":", row.incoming.predecessor, ",\"destination\":", row.incoming.destination, ",\"temporary\":", row.incoming.temporary, ",\"sourceTemp\":")) return false; }{ if(!id_or_null(output,row.incoming.source)) return false; }
            { if(!write_report(output, ",\"branch\":")) return false; }{ if(!id_or_null(output,row.branch)) return false; }
            { if(!write_report(output, ",\"trueEdge\":", (row.true_edge?"true":"false"), ",\"signedState\":", unsigned(row.signed_range.state), ",\"unsignedState\":", unsigned(row.unsigned_range.state))) return false; }
            if(row.signed_range.interval.known)
                { if(!write_report(output, ",\"minimumSigned\":", row.signed_range.interval.minimum, ",\"maximumSigned\":", row.signed_range.interval.maximum)) return false; }
            if(row.unsigned_range.interval.known)
                { if(!write_report(output, ",\"minimumUnsigned\":", row.unsigned_range.interval.minimum, ",\"maximumUnsigned\":", row.unsigned_range.interval.maximum)) return false; }
            { if(!write_report(output, '}')) return false; }
        }
        { if(!write_report(output, "],\"phiIncomingConstants\":[")) return false; }
        for(std::size_t j=0;j<f.phi_constants.observations.size();++j) {
            if(j){ if(!write_report(output, ',')) return false; }
            const auto& row=f.phi_constants.observations[j];
            { if(!write_report(output, "{\"predecessor\":", row.predecessor, ",\"successor\":", row.successor, ",\"destination\":", row.destination, ",\"status\":", unsigned(row.status), ",\"sourceTemp\":")) return false; }{ if(!id_or_null(output,row.source_temporary)) return false; }
            if(row.value){ if(!write_report(output, ",\"value\":", *row.value)) return false; }
            { if(!write_report(output, '}')) return false; }
        }
        { if(!write_report(output, "],\"copyLifetimeEffects\":[")) return false; }
        auto copy_range=[&](const LowirCopyLocalRange& range) {
            { if(!write_report(output, "{\"slot\":")) return false; }{ if(!id_or_null(output,range.slot)) return false; }
            if(range.offset){ if(!write_report(output, ",\"offset\":", *range.offset)) return false; }
            if(range.bytes){ if(!write_report(output, ",\"bytes\":", *range.bytes)) return false; }
            { if(!write_report(output, '}')) return false; }
            return output.good();
        };
        for(std::size_t j=0;j<f.copy_lifetime_effects.size();++j) {
            if(j){ if(!write_report(output, ',')) return false; }
            const auto& row=f.copy_lifetime_effects[j];
            { if(!write_report(output, "{\"instruction\":", row.instruction, ",\"zeroInit\":", (row.zero_init?"true":"false"), ",\"sourceRange\":")) return false; }if(!copy_range(row.source_range)) return false;
            { if(!write_report(output, ",\"destinationRange\":")) return false; }if(!copy_range(row.destination_range)) return false;
            if(row.origin_match.same_slot){ if(!write_report(output, ",\"sameSlot\":", (*row.origin_match.same_slot?"true":"false"))) return false; }
            if(row.origin_match.same_range){ if(!write_report(output, ",\"sameRange\":", (*row.origin_match.same_range?"true":"false"))) return false; }
            if(row.initialization_present){ if(!write_report(output, ",\"completeSlotInitialization\":", (row.initialization.complete_slot?"true":"false"))) return false; }
            { if(!write_report(output, ",\"line\":", row.location.line, ",\"column\":", row.location.column, '}')) return false; }
        }
        { if(!write_report(output, "],\"memoryTransferOverlap\":[")) return false; }
        for(std::size_t j=0;j<f.transfer_overlaps.size();++j) {
            if(j){ if(!write_report(output, ',')) return false; }
            const auto& r=f.transfer_overlaps[j];
            { if(!write_report(output, "{\"instruction\":", r.instruction, ",\"relation\":", unsigned(r.overlap.relation), ",\"sameSlot\":", (r.overlap.same_slot?"true":"false"), ",\"policy\":", unsigned(r.policy), ",\"sourceSlot\":")) return false; }{ if(!id_or_null(output,r.source.slot)) return false; }
            { if(!write_report(output, ",\"destinationSlot\":")) return false; }{ if(!id_or_null(output,r.destination.slot)) return false; }
            if(r.source.offset){ if(!write_report(output, ",\"sourceOffset\":", *r.source.offset)) return false; }
            if(r.destination.offset){ if(!write_report(output, ",\"destinationOffset\":", *r.destination.offset)) return false; }
            if(r.source.bytes){ if(!write_report(output, ",\"sourceBytes\":", *r.source.bytes)) return false; }
            if(r.destination.bytes){ if(!write_report(output, ",\"destinationBytes\":", *r.destination.bytes)) return false; }
            { if(!write_report(output, '}')) return false; }
        }
        { if(!write_report(output, "],\"releaseAcquireCandidates\":{\"advisory\":true,\"truncated\":", (f.release_acquire.truncated?"true":"false"), ",\"pairs\":[")) return false; }
        for(std::size_t j=0;j<f.release_acquire.potential_pairs.size();++j) {
            if(j){ if(!write_report(output, ',')) return false; }
            const auto& r=f.release_acquire.potential_pairs[j];
            { if(!write_report(output, "{\"release\":", r.release.instruction, ",\"acquire\":", r.acquire.instruction, ",\"storageKind\":", unsigned(r.storage.kind), ",\"storageId\":")) return false; }{ if(!id_or_null(output,r.storage.id)) return false; }{ if(!write_report(output, '}')) return false; }
        }
        { if(!write_report(output, "],\"unknownOrigins\":[")) return false; }
        for(std::size_t j=0;j<f.release_acquire.unknown_origins.size();++j) {
            if(j){ if(!write_report(output, ',')) return false; }
            const auto& r=f.release_acquire.unknown_origins[j];
            { if(!write_report(output, "{\"instruction\":", r.instruction, ",\"temporary\":")) return false; }{ if(!id_or_null(output,r.pointer)) return false; }{ if(!write_report(output, '}')) return false; }
        }
        { if(!write_report(output, "]},\"mixedAtomicAccesses\":{\"advisory\":true,\"truncated\":", (f.mixed_atomic.truncated?"true":"false"), ",\"comparisons\":", f.mixed_atomic.comparisons, ",\"pairs\":[")) return false; }
        for(std::size_t j=0;j<f.mixed_atomic.potential_pairs.size();++j) {
            if(j){ if(!write_report(output, ',')) return false; }
            const auto& row=f.mixed_atomic.potential_pairs[j];
            { if(!write_report(output, "{\"atomicInstruction\":", row.atomic.instruction, ",\"plainInstruction\":", row.plain_instruction, ",\"atomicOpcode\":", unsigned(row.atomic.opcode), ",\"atomicOrder\":", unsigned(row.atomic.order), ",\"atomicEffect\":", unsigned(row.atomic.effect), ",\"plainAccess\":", unsigned(row.plain_access), ",\"storageKind\":", unsigned(row.storage.kind), ",\"storageId\":")) return false; }
            { if(!id_or_null(output,row.storage.id)) return false; } { if(!write_report(output, '}')) return false; }
        }
        auto unknown_accesses=[&](const auto& rows) {
            for(std::size_t j=0;j<rows.size();++j) {
                if(j){ if(!write_report(output, ',')) return false; }
                { if(!write_report(output, "{\"instruction\":", rows[j].instruction, ",\"temporary\":")) return false; }
                { if(!id_or_null(output,rows[j].pointer)) return false; } { if(!write_report(output, '}')) return false; }
            }
            return output.good();
        };
        { if(!write_report(output, "],\"unknownAtomicOrigins\":[")) return false; } if(!unknown_accesses(f.mixed_atomic.unknown_atomic_origins)) return false;
        { if(!write_report(output, "],\"unknownPlainOrigins\":[")) return false; } if(!unknown_accesses(f.mixed_atomic.unknown_plain_origins)) return false;
        { if(!write_report(output, "]},\"atomicOrders\":[")) return false; }
        for(std::size_t j=0;j<f.atomics.size();++j){if(j){ if(!write_report(output, ',')) return false; }const auto& r=f.atomics[j];
            { if(!write_report(output, "{\"instruction\":", r.instruction, ",\"opcode\":", unsigned(r.opcode), ",\"order\":", unsigned(r.order), ",\"effect\":", unsigned(r.effect), '}')) return false; }}
        { if(!write_report(output, "],\"exceptionRegions\":[")) return false; }
        for(std::size_t j=0;j<f.eh_regions.markers.size();++j){if(j){ if(!write_report(output, ',')) return false; }const auto& r=f.eh_regions.markers[j];
            { if(!write_report(output, "{\"instruction\":", r.instruction, ",\"block\":", r.block, ",\"kind\":", unsigned(r.kind), ",\"line\":", r.source.line, ",\"column\":", r.source.column, '}')) return false; }}
        { if(!write_report(output, "],\"nativeExceptionFlow\":{\"kind\":\"declared-handler-may-reach\",\"paths\":[")) return false; }
        for(std::size_t j=0;j<f.exception_flow.paths.size();++j) {
            if(j) { if(!write_report(output, ',')) return false; }
            const auto& path=f.exception_flow.paths[j];
            { if(!write_report(output, "{\"originMarker\":", path.edge.origin, ",\"from\":", path.edge.from, ",\"handlerBlock\":", path.edge.to, ",\"handlerMarker\":", path.edge.handler_marker, ",\"reachableBlocks\":")) return false; } { if(!numbers(output,path.reachable_blocks)) return false; }
            { if(!write_report(output, ",\"initSites\":[")) return false; }
            for(std::size_t k=0;k<path.init_sites.size();++k) {
                if(k) { if(!write_report(output, ',')) return false; }
                const auto& site=path.init_sites[k];
                { if(!write_report(output, "{\"node\":", site.node, ",\"instruction\":", site.instruction, ",\"block\":", site.block, ",\"line\":", site.location.line, ",\"column\":", site.location.column, '}')) return false; }
            }
            { if(!write_report(output, "],\"stackObservations\":[")) return false; }
            for(std::size_t k=0;k<path.stack_observations.size();++k) {
                if(k) { if(!write_report(output, ',')) return false; }
                const auto& observation=path.stack_observations[k];
                { if(!write_report(output, "{\"instruction\":", observation.instruction, ",\"block\":", observation.block, ",\"allocation\":", observation.allocation, ",\"restore\":", observation.restore, '}')) return false; }
            }
            { if(!write_report(output, "],\"stackUnsupported\":", path.stack_unsupported.size(), '}')) return false; }
        }
        { if(!write_report(output, "],\"issues\":[")) return false; }
        for(std::size_t j=0;j<f.exception_flow.issues.size();++j) {
            if(j) { if(!write_report(output, ',')) return false; }
            const auto& issue=f.exception_flow.issues[j];
            { if(!write_report(output, "{\"kind\":", unsigned(issue.kind), ",\"instruction\":")) return false; } { if(!id_or_null(output,issue.instruction)) return false; }
            { if(!write_report(output, ",\"block\":")) return false; } { if(!id_or_null(output,issue.block)) return false; } { if(!write_report(output, '}')) return false; }
        }
        const auto lifetime_policy=evaluate_native_strict_lifetime_policy(f);
        { if(!write_report(output, "]},\"nativeStrictLifetime\":{\"scope\":\"local-stack-epoch\",\"status\":")) return false; }
        switch(lifetime_policy.status) {
        case StrictLifetimeStatus::safe_verified: { if(!quote(output,"covered-no-findings")) return false; } break;
        case StrictLifetimeStatus::proven_violation: { if(!quote(output,"proven-violation")) return false; } break;
        case StrictLifetimeStatus::advisory_only: { if(!quote(output,"advisory-only")) return false; } break;
        case StrictLifetimeStatus::unsupported: { if(!quote(output,"unsupported")) return false; } break;
        }
        { if(!write_report(output, ",\"provenViolationCount\":", lifetime_policy.proven_violation_count, ",\"advisoryCount\":", lifetime_policy.advisory_count, ",\"unsupportedCount\":", lifetime_policy.unsupported_count, ",\"findings\":[")) return false; }
        for(std::size_t j=0;j<lifetime_policy.findings.size();++j) {
            if(j) { if(!write_report(output, ',')) return false; }
            const auto& finding=lifetime_policy.findings[j];
            { if(!write_report(output, "{\"kind\":")) return false; } { if(!quote(output,finding.kind==StrictLifetimeFindingKind::proven_violation
                ?"proven-violation":finding.kind==StrictLifetimeFindingKind::advisory?"advisory":"unsupported")) return false; }
            { if(!write_report(output, ",\"code\":")) return false; } { if(!quote(output,finding.rule_code)) return false; }
            { if(!write_report(output, ",\"source\":")) return false; } { if(!quote(output,finding.source_file)) return false; }
            { if(!write_report(output, ",\"line\":", finding.location.line, ",\"column\":", finding.location.column, ",\"columnUnit\":\"byte\",\"detail\":")) return false; } { if(!quote(output,finding.detail)) return false; }
            { if(!write_report(output, ",\"instruction\":")) return false; } { if(!id_or_null(output,finding.instruction)) return false; }
            { if(!write_report(output, ",\"allocation\":")) return false; } { if(!id_or_null(output,finding.allocation)) return false; }
            { if(!write_report(output, ",\"restore\":")) return false; } { if(!id_or_null(output,finding.restore)) return false; } { if(!write_report(output, '}')) return false; }
        }
        { if(!write_report(output, "]},\"inductionPatterns\":[")) return false; }
        for(std::size_t j=0;j<f.induction.size();++j){if(j){ if(!write_report(output, ',')) return false; }const auto& r=f.induction[j];
            { if(!write_report(output, "{\"header\":", r.header, ",\"latch\":", r.latch, ",\"temporary\":", r.induction, ",\"update\":", r.update, ",\"initialKind\":", unsigned(r.initial.kind), ",\"initialIndex\":", r.initial.index, ",\"stride\":", r.stride, '}')) return false; }}
        { if(!write_report(output, "],\"affineLoopBounds\":[")) return false; }
        for(std::size_t j=0;j<f.affine_loop_bounds.size();++j) {
            if(j){ if(!write_report(output, ',')) return false; }
            const auto& row=f.affine_loop_bounds[j];
            { if(!write_report(output, "{\"header\":", row.header, ",\"latch\":", row.latch, ",\"exit\":", row.exit, ",\"temporary\":", row.induction, ",\"comparison\":", row.comparison, ",\"stride\":", row.stride, ",\"width\":", row.width, ",\"initial\":", row.initial, ",\"bound\":", row.bound)) return false; }
            if(row.trip_count){ if(!write_report(output, ",\"continuingHeaderVisits\":", row.trip_count->continuing_headers, ",\"terminalValue\":", row.trip_count->terminal_value)) return false; }
            else { if(!write_report(output, ",\"continuingHeaderVisits\":null")) return false; }
            { if(!write_report(output, '}')) return false; }
        }
        { if(!write_report(output, "],\"valueIntervals\":[")) return false; }
        bool interval_first=true;
        for(std::size_t j=0;j<f.value_intervals.temps.size();++j){
            const auto& r=f.value_intervals.temps[j];if(!r.known)continue;
            if(!interval_first){ if(!write_report(output, ',')) return false; }interval_first=false;
            { if(!write_report(output, "{\"temporary\":", j, ",\"width\":", r.width, ",\"minimumUnsigned\":", r.minimum, ",\"maximumUnsigned\":", r.maximum, '}')) return false; }
        }
        { if(!write_report(output, "],\"knownBits\":{\"converged\":", (f.known_bits.converged?"true":"false"), ",\"rounds\":", f.known_bits.rounds, ",\"rows\":[")) return false; }
        bool first_bits=true;
        for(std::size_t j=0;j<f.known_bits.temps.size();++j) {
            const auto& r=f.known_bits.temps[j];
            if(!r.width || !(r.known_zero || r.known_one)) continue;
            if(!first_bits){ if(!write_report(output, ',')) return false; }first_bits=false;
            { if(!write_report(output, "{\"temporary\":", j, ",\"width\":", r.width, ",\"knownZero\":", r.known_zero, ",\"knownOne\":", r.known_one, '}')) return false; }
        }
        { if(!write_report(output, "]},\"unsignedBranchRanges\":[")) return false; }
        for(std::size_t j=0;j<f.unsigned_branch_ranges.size();++j) {
            if(j) { if(!write_report(output, ',')) return false; }
            const auto& r=f.unsigned_branch_ranges[j];
            { if(!write_report(output, "{\"branch\":", r.branch, ",\"comparison\":", r.comparison, ",\"destination\":", r.destination, ",\"temporary\":", r.subject, ",\"trueEdge\":", (r.true_edge?"true":"false"), ",\"relation\":", unsigned(r.relation), ",\"literal\":", r.literal, ",\"state\":", unsigned(r.result.state))) return false; }
            if(r.result.interval.known){ if(!write_report(output, ",\"minimumUnsigned\":", r.result.interval.minimum, ",\"maximumUnsigned\":", r.result.interval.maximum)) return false; }
            { if(!write_report(output, '}')) return false; }
        }
        { if(!write_report(output, "],\"signedRanges\":[")) return false; }
        bool first_signed=true;
        for(std::size_t j=0;j<f.signed_ranges.temps.size();++j){
            if(!f.signed_ranges.temps[j].known)continue;
            if(!first_signed){ if(!write_report(output, ',')) return false; }first_signed=false;
            const auto& row=f.signed_ranges.temps[j];
            { if(!write_report(output, "{\"temporary\":", j, ",\"width\":", row.width, ",\"minimum\":", row.minimum, ",\"maximum\":", row.maximum, '}')) return false; }
        }
        { if(!write_report(output, "],\"signedBranchRanges\":[")) return false; }
        for(std::size_t j=0;j<f.signed_branch_ranges.size();++j) {
            if(j){ if(!write_report(output, ',')) return false; }
            const auto& row=f.signed_branch_ranges[j];
            { if(!write_report(output, "{\"branch\":", row.branch, ",\"comparison\":", row.comparison, ",\"destination\":", row.destination, ",\"temporary\":", row.subject, ",\"trueEdge\":", (row.true_edge?"true":"false"), ",\"state\":", unsigned(row.result.state))) return false; }
            if(row.result.interval.known){ if(!write_report(output, ",\"minimum\":", row.result.interval.minimum, ",\"maximum\":", row.result.interval.maximum)) return false; }
            { if(!write_report(output, '}')) return false; }
        }
        { if(!write_report(output, "],\"nullBranchEdges\":[")) return false; }
        for(std::size_t j=0;j<f.null_branch_edges.size();++j) {
            if(j){ if(!write_report(output, ',')) return false; }
            const auto& row=f.null_branch_edges[j];
            { if(!write_report(output, "{\"branch\":", row.branch, ",\"comparison\":", row.compare, ",\"sourceBlock\":", row.source, ",\"destination\":", row.destination, ",\"temporary\":", row.pointer, ",\"trueEdge\":", (row.true_edge?"true":"false"), ",\"state\":", unsigned(row.state), '}')) return false; }
        }
        { if(!write_report(output, "],\"signedRangeBatch\":{\"cpuBatches\":", f.signed_ranges.cpu_batches, ",\"gpuBatches\":", f.signed_ranges.gpu_batches, ",\"converged\":", (f.signed_ranges.converged?"true":"false"), ",\"error\":")) return false; }
        { if(!quote(output,f.signed_ranges.device_error)) return false; }{ if(!write_report(output, "},\"indexRangeBatch\":{")) return false; }
        { if(!stage_fields(output,f.index_range_stage)) return false; }{ if(!write_report(output, ",\"advisory\":true},\"indexRanges\":[")) return false; }
        for(std::size_t j=0;j<f.index_ranges.size();++j){
            if(j){ if(!write_report(output, ',')) return false; }const auto& row=f.index_ranges[j];
            { if(!write_report(output, "{\"instruction\":", row.instruction, ",\"slot\":")) return false; }{ if(!id_or_null(output,row.slot)) return false; }
            { if(!write_report(output, ",\"status\":", unsigned(row.status), ",\"minimumOffset\":", row.minimum_offset, ",\"maximumOffset\":", row.maximum_offset, ",\"slotBytes\":", row.slot_bytes, ",\"line\":", row.location.line, ",\"column\":", row.location.column, ",\"columnUnit\":\"byte\",\"source\":")) return false; }
            { if(!quote(output,row.source_file)) return false; }{ if(!write_report(output, '}')) return false; }
        }
        { if(!write_report(output, "],\"integerFaults\":{\"status\":")) return false; }
        { if(!quote(output,f.integer_faults_computed?"computed":"unavailable")) return false; }
        { if(!write_report(output, ",\"advisory\":true,\"execution\":\"cpu\",\"reachability\":\"unknown\",\"records\":[")) return false; }
        for(std::size_t j=0;j<f.integer_faults.size();++j) {
            if(j) { if(!write_report(output, ',')) return false; }
            const auto& row=f.integer_faults[j];
            const char* kind=row.kind==IntegerFaultKind::divide_by_zero?"divide-by-zero":
                row.kind==IntegerFaultKind::signed_divide_overflow?"signed-divide-overflow":"shift-count-outside-width";
            const auto operand=[&](const IntegerOperandEvidence& evidence) {
                { if(!write_report(output, "{\"kind\":")) return false; }
                { if(!quote(output,evidence.kind==IntegerEvidenceKind::literal?"literal":
                    evidence.kind==IntegerEvidenceKind::constant_fact?"constant-fact":"unknown")) return false; }
                { if(!write_report(output, ",\"bits\":")) return false; }
                if(evidence.kind==IntegerEvidenceKind::unknown) { if(!write_report(output, "null")) return false; } else { if(!write_report(output, evidence.bits)) return false; }
                { if(!write_report(output, '}')) return false; }
                return output.good();
            };
            { if(!write_report(output, "{\"kind\":")) return false; }{ if(!quote(output,kind)) return false; }
            { if(!write_report(output, ",\"instruction\":", row.instruction, ",\"block\":", row.block, ",\"width\":", unsigned(row.width), ",\"lhs\":")) return false; }if(!operand(row.lhs)) return false;{ if(!write_report(output, ",\"rhs\":")) return false; }if(!operand(row.rhs)) return false;
            { if(!write_report(output, ",\"line\":", row.location.line, ",\"column\":", row.location.column, ",\"columnUnit\":\"byte\",\"source\":")) return false; }
            { if(!quote(output,row.source_file)) return false; }{ if(!write_report(output, '}')) return false; }
        }
        { if(!write_report(output, "]},\"leafRegisterPlan\":{\"status\":", unsigned(f.leaf_register_plan.status), ",\"reason\":")) return false; }
        { if(!quote(output,f.leaf_register_plan.reason?f.leaf_register_plan.reason:"")) return false; }
        { if(!write_report(output, ",\"assignments\":[")) return false; }
        for(std::size_t j=0;j<f.leaf_register_plan.assignments.size();++j){
            if(j){ if(!write_report(output, ',')) return false; }const auto& row=f.leaf_register_plan.assignments[j];
            { if(!write_report(output, "{\"temporary\":", row.value, ",\"register\":", unsigned(row.reg), '}')) return false; }
        }
        { if(!write_report(output, "]},\"memoryCopies\":[")) return false; }

        for(std::size_t j=0;j<f.memory_copies.size();++j){
            if(j){ if(!write_report(output, ',')) return false; }const auto& r=f.memory_copies[j];
            { if(!write_report(output, "{\"instruction\":", r.instruction, ",\"zeroInit\":", (r.zero_init?"true":"false"), ",\"extentKnown\":", (r.extent_known?"true":"false"), ",\"bytes\":", r.bytes, ",\"sourceKind\":", unsigned(r.source.kind), ",\"sourceIndex\":", r.source.index, ",\"destinationKind\":", unsigned(r.destination.kind), ",\"destinationIndex\":", r.destination.index, ",\"overlap\":", unsigned(r.overlap), '}')) return false; }
        }
        { if(!write_report(output, "],\"memoryInitialization\":[")) return false; }
        for(std::size_t j=0;j<f.memory_initialization.size();++j){
            if(j){ if(!write_report(output, ',')) return false; }const auto& row=f.memory_initialization[j];
            { if(!write_report(output, "{\"instruction\":", row.instruction, ",\"slot\":", row.slot, ",\"offset\":", row.byte_offset, ",\"size\":", row.bytes, ",\"zeroInit\":", (row.zero_init?"true":"false"), ",\"sourceKnown\":", (row.source_known?"true":"false"), ",\"completeSlot\":", (row.complete_slot?"true":"false"), ",\"line\":", row.location.line, ",\"column\":", row.location.column, ",\"columnUnit\":\"byte\",\"source\":")) return false; }{ if(!quote(output,row.source_file)) return false; }{ if(!write_report(output, '}')) return false; }
        }
        { if(!write_report(output, "],\"stackLifetime\":{")) return false; }{ if(!stage_fields(output,f.stack_lifetime_stage)) return false; }
        { if(!write_report(output, ",\"advisory\":true,\"rounds\":", f.stack_lifetime.rounds, ",\"observations\":[")) return false; }
        for(std::size_t j=0;j<f.stack_lifetime.observations.size();++j){
            if(j){ if(!write_report(output, ',')) return false; }const auto& row=f.stack_lifetime.observations[j];
            { if(!write_report(output, "{\"instruction\":", row.instruction, ",\"temporary\":", row.address_temp, ",\"allocation\":", row.allocation, ",\"restore\":", row.restore, ",\"block\":", row.block, ",\"line\":", row.location.line, ",\"column\":", row.location.column, ",\"columnUnit\":\"byte\",\"source\":")) return false; }{ if(!quote(output,row.source_file)) return false; }{ if(!write_report(output, '}')) return false; }
        }
        { if(!write_report(output, "],\"fixedFrameReads\":[")) return false; }
        for(std::size_t j=0;j<f.stack_lifetime.fixed_frame_reads.size();++j) {
            if(j){ if(!write_report(output, ',')) return false; }
            const auto& row=f.stack_lifetime.fixed_frame_reads[j];
            { if(!write_report(output, "{\"instruction\":", row.instruction, ",\"temporary\":", row.address_temp,
                ",\"slot\":", row.slot, ",\"offset\":", row.offset, ",\"width\":", row.width,
                ",\"depth\":", row.depth, '}')) return false; }
        }
        { if(!write_report(output, "],\"unsupported\":", f.stack_lifetime.unsupported.size(), "},\"liveAliases\":{")) return false; }
        { if(!stage_fields(output,f.live_borrow_stage)) return false; }{ if(!write_report(output, ",\"advisory\":true,\"rows\":[")) return false; }
        for(std::size_t j=0;j<f.live_borrows.rows.size();++j){
            if(j){ if(!write_report(output, ',')) return false; }const auto& row=f.live_borrows.rows[j];
            { if(!write_report(output, "{\"instruction\":", row.instruction, ",\"temporary\":", row.temporary, ",\"slot\":", row.slot, ",\"reason\":", unsigned(row.reason), ",\"line\":", row.location.line, ",\"column\":", row.location.column, ",\"columnUnit\":\"byte\",\"source\":")) return false; }{ if(!quote(output,row.source_file)) return false; }{ if(!write_report(output, '}')) return false; }
        }
        { if(!write_report(output, "]},\"feasibleCfg\":{")) return false; }{ if(!stage_fields(output,f.feasible_cfg_stage)) return false; }
        { if(!write_report(output, ",\"blockIds\":")) return false; }{ if(!numbers(output,f.feasible_cfg.cfg.block_ids)) return false; }
        { if(!write_report(output, ",\"reachable\":")) return false; }{ if(!numbers(output,f.feasible_cfg.reachability.reachable)) return false; }
        { if(!write_report(output, ",\"edges\":[")) return false; }
        for(std::size_t j=0;j<f.feasible_cfg.edges.size();++j){
            if(j){ if(!write_report(output, ',')) return false; }const auto& edge=f.feasible_cfg.edges[j];
            { if(!write_report(output, "{\"from\":", edge.from, ",\"to\":", edge.to, ",\"instruction\":", edge.instruction, ",\"eliminated\":", (edge.eliminated?"true":"false"), '}')) return false; }
        }
        { if(!write_report(output, "]},\"unusedPureValues\":[")) return false; }
        for(std::size_t j=0;j<f.unused_values.size();++j){if(j){ if(!write_report(output, ',')) return false; }const auto& r=f.unused_values[j];
            { if(!write_report(output, "{\"instruction\":", r.instruction, ",\"temporary\":", r.result, '}')) return false; }}
        { if(!write_report(output, "],\"loopInvariants\":[")) return false; }
        for(std::size_t j=0;j<f.loop_invariants.loops.size();++j){
            if(j){ if(!write_report(output, ',')) return false; }const auto& loop=f.loop_invariants.loops[j];
            { if(!write_report(output, "{\"header\":", loop.header, ",\"instructions\":")) return false; }{ if(!numbers(output,loop.instructions)) return false; }
            { if(!write_report(output, ",\"constantInstructions\":")) return false; }{ if(!numbers(output,loop.constant_instructions)) return false; }{ if(!write_report(output, '}')) return false; }
        }
        const auto& effect=f.effect_summary;
        { if(!write_report(output, "],\"memoryEffects\":{\"localReads\":", effect.local_reads, ",\"localWrites\":", effect.local_writes, ",\"unknownReads\":", effect.unknown_reads, ",\"unknownWrites\":", effect.unknown_writes, ",\"calls\":", effect.calls, ",\"unknownCalls\":", effect.unknown_calls, ",\"atomicOperations\":", effect.atomic_operations, ",\"mayUnwindCalls\":", effect.may_unwind_calls, "},\"blockSchedule\":[")) return false; }
        for(std::size_t j=0;j<f.schedule.blocks.size();++j){
            if(j){ if(!write_report(output, ',')) return false; }const auto& block=f.schedule.blocks[j];{ if(!write_report(output, "{\"block\":", block.block, ",\"batches\":[")) return false; }
            for(std::size_t k=0;k<block.batches.size();++k){if(k){ if(!write_report(output, ',')) return false; }const auto& batch=block.batches[k];
                { if(!write_report(output, "{\"barrier\":", (batch.barrier?"true":"false"), ",\"instructions\":")) return false; }{ if(!numbers(output,batch.instructions)) return false; }{ if(!write_report(output, '}')) return false; }}
            { if(!write_report(output, "]}")) return false; }
        }
        { if(!write_report(output, "],\"pointerAlignment\":[")) return false; }
        for(std::size_t j=0;j<f.pointer_alignment.rows.size();++j){
            if(j){ if(!write_report(output, ',')) return false; }const auto& row=f.pointer_alignment.rows[j];
            { if(!write_report(output, "{\"temporary\":", row.temp, ",\"alignment\":", row.alignment, '}')) return false; }
        }
        { if(!write_report(output, "],\"stackEpochAccesses\":[")) return false; }
        for(std::size_t j=0;j<f.stack_epochs.size();++j){
            if(j){ if(!write_report(output, ',')) return false; }const auto& row=f.stack_epochs[j];
            { if(!write_report(output, "{\"instruction\":", row.instruction, ",\"temporary\":", row.address_temp, ",\"allocation\":", row.allocation, ",\"restore\":", row.restore, ",\"block\":", row.block, ",\"line\":", row.location.line, ",\"column\":", row.location.column, '}')) return false; }
        }
        { if(!write_report(output, "],\"constantBranches\":[")) return false; }
        for(std::size_t j=0;j<f.branch_facts.branches.size();++j){
            if(j){ if(!write_report(output, ',')) return false; }const auto& row=f.branch_facts.branches[j];
            { if(!write_report(output, "{\"instruction\":", row.instruction, ",\"taken\":", row.taken, ",\"untaken\":", row.untaken, '}')) return false; }
        }
        { if(!write_report(output, "],\"cleanupExitPaths\":{\"mayReach\":true,\"truncated\":", (f.cleanup_exits.truncated?"true":"false"), ",\"rows\":[")) return false; }
        for(std::size_t j=0;j<f.cleanup_exits.rows.size();++j) {
            if(j){ if(!write_report(output, ',')) return false; }
            const auto& row=f.cleanup_exits.rows[j];
            { if(!write_report(output, "{\"origin\":")) return false; }{ if(!id_or_null(output,row.origin)) return false; }
            { if(!write_report(output, ",\"handler\":")) return false; }{ if(!id_or_null(output,row.handler)) return false; }
            { if(!write_report(output, ",\"exit\":")) return false; }{ if(!id_or_null(output,row.exit)) return false; }
            { if(!write_report(output, ",\"block\":")) return false; }{ if(!id_or_null(output,row.exit_block)) return false; }
            { if(!write_report(output, ",\"kind\":", unsigned(row.kind), ",\"line\":", row.location.line, ",\"column\":", row.location.column, '}')) return false; }
        }
        { if(!write_report(output, "]},\"returnSlotEscapes\":[")) return false; }
        for(std::size_t j=0;j<f.local.return_escapes.size();++j){
            if(j){ if(!write_report(output, ',')) return false; }
            const auto& r=f.local.return_escapes[j];
            { if(!write_report(output, "{\"instruction\":", r.instruction, ",\"temporary\":", r.temporary, ",\"slot\":", r.slot, ",\"exclusiveOrigin\":", (r.exclusive_origin?"true":"false"), ",\"line\":", r.location.line, ",\"column\":", r.location.column, ",\"columnUnit\":\"byte\",\"source\":")) return false; }
            { if(!quote(output,r.source_file)) return false; }{ if(!write_report(output, ",\"slotName\":")) return false; }{ if(!quote(output,r.slot_name)) return false; }{ if(!write_report(output, '}')) return false; }
        }
        { if(!write_report(output, "],\"callEffects\":[")) return false; }
        for(std::size_t j=0;j<f.local.calls.size();++j){
            if(j){ if(!write_report(output, ',')) return false; }
            const auto& r=f.local.calls[j];
            { if(!write_report(output, "{\"instruction\":", r.instruction, ",\"callee\":", r.callee, ",\"boundaryKnown\":", (r.boundary_known?"true":"false"), ",\"mayRead\":", (r.may_read?"true":"false"), ",\"mayWrite\":", (r.may_write?"true":"false"), ",\"mayUnwind\":", (r.may_unwind?"true":"false"), ",\"noReturn\":", (r.no_return?"true":"false"), '}')) return false; }
        }
        { if(!write_report(output, "],\"exceptionSites\":[")) return false; }
        for(std::size_t j=0;j<f.local.exception_sites.size();++j){
            if(j){ if(!write_report(output, ',')) return false; }
            const auto& r=f.local.exception_sites[j];
            { if(!write_report(output, "{\"instruction\":", r.instruction, ",\"opcode\":", static_cast<unsigned>(r.opcode), ",\"line\":", r.location.line, ",\"column\":", r.location.column, '}')) return false; }
        }
        { if(!write_report(output, "],\"phiParallelCopies\":[")) return false; }
        for(std::size_t j=0;j<f.phi_copies.edges.size();++j){
            if(j){ if(!write_report(output, ',')) return false; }
            const auto& e=f.phi_copies.edges[j];
            { if(!write_report(output, "{\"predecessor\":", e.predecessor, ",\"successor\":", e.successor, ",\"scratchCount\":", e.plan.scratch_count, ",\"copies\":[")) return false; }
            for(std::size_t k=0;k<e.plan.copies.size();++k){
                if(k){ if(!write_report(output, ',')) return false; }
                const auto& r=e.plan.copies[k];
                { if(!write_report(output, "{\"kind\":", static_cast<unsigned>(r.kind), ",\"destination\":", r.destination, ",\"sourceTemporary\":", r.source_temporary, ",\"scratch\":", r.scratch, ",\"transferIndex\":", r.transfer_index, '}')) return false; }
            }
            { if(!write_report(output, "]}")) return false; }
        }
        { if(!write_report(output, "],\"pointerOrigins\":{")) return false; }
        { if(!stage_fields(output,f.pointer_origin_stage)) return false; }
        { if(!write_report(output, ",\"advisory\":true,\"rounds\":", f.pointer_origins.rounds, ",\"rows\":[")) return false; }
        for(std::size_t j=0;j<f.pointer_origins.rows.size();++j) {
            if(j) { if(!write_report(output, ',')) return false; }
            const auto& row=f.pointer_origins.rows[j];
            { if(!write_report(output, "{\"temp\":", row.temp, ",\"unknown\":", (row.unknown?"true":"false"), ",\"origins\":[")) return false; }
            for(std::size_t k=0;k<row.origins.size();++k) {
                if(k) { if(!write_report(output, ',')) return false; }
                const auto& origin=row.origins[k];
                const char* kind=origin.kind==PointerOriginKind::slot?"slot":origin.kind==PointerOriginKind::global?"global":"nullable";
                { if(!write_report(output, "{\"kind\":")) return false; } { if(!quote(output,kind)) return false; }
                { if(!write_report(output, ",\"id\":")) return false; } { if(!id_or_null(output,origin.id)) return false; } { if(!write_report(output, '}')) return false; }
            }
            { if(!write_report(output, "]}")) return false; }
        }
        { if(!write_report(output, "],\"dereferences\":[")) return false; }
        for(std::size_t j=0;j<f.pointer_dereferences.size();++j) {
            if(j) { if(!write_report(output, ',')) return false; }
            const auto& d=f.pointer_dereferences[j];
            { if(!write_report(output, "{\"instruction\":", d.instruction, ",\"addressTemp\":")) return false; } { if(!id_or_null(output,d.address_temp)) return false; }
            { if(!write_report(output, ",\"kind\":")) return false; } { if(!quote(output,d.kind==PointerDereferenceKind::explicit_null?"explicit-null":"nullable")) return false; }
            { if(!write_report(output, ",\"access\":")) return false; } { if(!quote(output,d.access==PointerAccessKind::load?"load":"store")) return false; }
            { if(!write_report(output, ",\"fileId\":", d.location.file, ",\"line\":", d.location.line, ",\"column\":", d.location.column)) return false; }
            if(!d.source_file.empty() && d.location.line && d.location.column) { { if(!write_report(output, ",\"source\":")) return false; } { if(!quote(output,d.source_file)) return false; } { if(!write_report(output, ",\"columnUnit\":\"byte\"")) return false; } }
            { if(!write_report(output, '}')) return false; }
        }
        { if(!write_report(output, "]},\"localInitialization\":{")) return false; }
        { if(!stage_fields(output,f.init_stage)) return false; }
        { if(!write_report(output, ",\"advisory\":true,\"slots\":")) return false; }
        std::vector<std::uint32_t> init_slots;
        for(const auto& partition:f.init_partitions.partitions)
            init_slots.insert(init_slots.end(),partition.fact_to_slot.begin(),partition.fact_to_slot.end());
        { if(!numbers(output,init_slots)) return false; }
        { if(!write_report(output, ",\"partitions\":[")) return false; }
        for(std::size_t p=0;p<f.init_partitions.partitions.size();++p) {
            if(p){ if(!write_report(output, ',')) return false; }
            { if(!write_report(output, "{\"slots\":")) return false; }{ if(!numbers(output,f.init_partitions.partitions[p].fact_to_slot)) return false; }
            if(p<f.partition_results.size()) {
                { if(!write_report(output, ",\"device\":")) return false; }{ if(!quote(output,device_name(f.partition_results[p].used))) return false; }
                { if(!write_report(output, ",\"rounds\":", f.partition_results[p].rounds)) return false; }
            }
            { if(!write_report(output, '}')) return false; }
        }
        { if(!write_report(output, ']')) return false; }
        { if(!write_report(output, ",\"diagnostics\":[")) return false; }
        for(std::size_t j=0;j<f.init_diagnostics.size();++j) {
            if(j) { if(!write_report(output, ',')) return false; }
            const auto& d=f.init_diagnostics[j];
            { if(!write_report(output, "{\"slot\":", d.slot, ",\"instruction\":", d.instruction, ",\"fileId\":", d.location.file, ",\"line\":", d.location.line, ",\"column\":", d.location.column)) return false; }
            if (!d.source_file.empty() && d.location.line && d.location.column) { { if(!write_report(output, ",\"source\":")) return false; } { if(!quote(output,d.source_file)) return false; } { if(!write_report(output, ",\"columnUnit\":\"byte\"")) return false; } }
            if (!d.slot_name.empty()) { { if(!write_report(output, ",\"slotName\":")) return false; } { if(!quote(output,d.slot_name)) return false; } }
            { if(!write_report(output, "}")) return false; }
        }
        { if(!write_report(output, "]},\"useDef\":{")) return false; } { if(!stage_fields(output,f.use_def_stage)) return false; }
        { if(!write_report(output, ",\"instructionIds\":")) return false; } { if(!numbers(output,f.use_def_input.instruction_ids)) return false; } { if(!write_report(output, ",\"parameterIds\":")) return false; } { if(!numbers(output,f.use_def_input.parameter_ids)) return false; }
        { if(!write_report(output, ",\"uses\":[")) return false; }
        for(std::size_t i=0;i<f.use_def.uses.size();++i) {
            if(i) { if(!write_report(output, ',')) return false; }
            const auto& use=f.use_def.uses[i];
            { if(!write_report(output, "{\"value\":", use.value_id, ",\"instruction\":")) return false; }
            { if(!id_or_null(output,use.instruction_id<f.use_def_input.instruction_ids.size()?f.use_def_input.instruction_ids[use.instruction_id]:lowir::kNoId)) return false; }
            { if(!write_report(output, ",\"definition\":")) return false; }
            { if(!id_or_null(output,use.defining_instruction_id<f.use_def_input.instruction_ids.size()?f.use_def_input.instruction_ids[use.defining_instruction_id]:lowir::kNoId)) return false; }
            { if(!write_report(output, ",\"definitionKind\":")) return false; }
            const char* definition_kind="instruction";
            if(use.defining_instruction_id==use_def_unresolved) {
                definition_kind="unresolved";
                const auto& parameters=f.use_def_input.parameter_ids;
                for(std::size_t parameter=0;parameter<parameters.size();++parameter) {
                    if(parameters[parameter]==use.value_id) {definition_kind="parameter";break;}
                }
            }
            { if(!quote(output,definition_kind)) return false; }
            { if(!write_report(output, '}')) return false; }
        }
        { if(!write_report(output, "],\"useOffsets\":")) return false; } { if(!numbers(output,f.use_def.use_offsets)) return false; } { if(!write_report(output, ",\"useIndices\":")) return false; } { if(!numbers(output,f.use_def.use_indices)) return false; }
        { if(!write_report(output, "},\"literalFolds\":{")) return false; } { if(!stage_fields(output,f.fold_stage)) return false; } { if(!write_report(output, ",\"candidateInstructions\":[")) return false; }
        for(std::size_t i=0;i<f.fold_input.items.size();++i) { if(i) { if(!write_report(output, ',')) return false; } { if(!write_report(output, f.fold_input.items[i].instruction)) return false; } }
        { if(!write_report(output, "],\"values\":[")) return false; }
        for(std::size_t i=0;i<f.fold.values.size();++i) {
            if(i) { if(!write_report(output, ',')) return false; }
            const auto& value=f.fold.values[i];
            { if(!write_report(output, "{\"instruction\":", value.instruction, ",\"status\":")) return false; } { if(!quote(output,fold_status(value.status))) return false; }
            { if(!write_report(output, ",\"value\":")) return false; } if(value.value) { if(!write_report(output, *value.value)) return false; } else { if(!write_report(output, "null")) return false; } { if(!write_report(output, '}')) return false; }
        }
        { if(!write_report(output, "],\"skippedInstructions\":")) return false; } { if(!numbers(output,f.skipped_folds)) return false; }
        { if(!write_report(output, ",\"skippedReason\":\"outside independent supported integer-literal operations\"")) return false; }
        { if(!write_report(output, "},\"types\":{\"status\":")) return false; } { if(!quote(output,f.type_error.empty()?"computed":f.signature==lowir::kNoId?"unsupported":"error")) return false; }
        { if(!write_report(output, ",\"device\":\"cpu\",\"cpuOnly\":true")) return false; }
        if(!f.type_error.empty()) { { if(!write_report(output, ",\"message\":")) return false; } { if(!quote(output,f.type_error)) return false; } }
        { if(!write_report(output, ",\"rows\":[")) return false; }
        for(std::size_t i=0;i<f.types.size();++i) {
            if(i) { if(!write_report(output, ',')) return false; }
            { if(!write_report(output, "{\"source\":")) return false; } { if(!quote(output,source_name(f.types.sources()[i]))) return false; } { if(!write_report(output, ",\"index\":", f.types.indices()[i], ",\"definition\":")) return false; }
            { if(!id_or_null(output,f.types.definitions()[i])) return false; } { if(!write_report(output, ",\"kind\":")) return false; } { if(!quote(output,lowir::spelling(f.types.kinds()[i]))) return false; }
            { if(!write_report(output, ",\"byteWidth\":", f.types.byte_widths()[i], ",\"byteAlignment\":", f.types.byte_alignments()[i], ",\"objectSpan\":", f.types.object_spans()[i])) return false; }
            const auto integer=query_lowir_integer_type(f.types.kinds()[i]);
            { if(!write_report(output, ",\"integerQuery\":{\"supported\":", (integer.supported?"true":"false"))) return false; }
            if(integer.supported) {
                { if(!write_report(output, ",\"bits\":", unsigned(integer.value.bits), ",\"signedness\":")) return false; }
                { if(!quote(output,f.types.kinds()[i]==lowir::TypeKind::I64?"neutral":integer.value.sign==LowIrIntegerSign::signed_integer?"signed":"unsigned")) return false; }
            }
            { if(!write_report(output, "}}")) return false; }
        }
        { if(!write_report(output, "]}}")) return false; }
    }
    { if(!write_report(output, seal?"]":"]}\n")) return false; } return output.good();
}

} // namespace

bool evaluate_native_program_preopt_scope(const lowir::Program& program,const LowirFacts& facts,
        const NativeProgramSites& sites,NativeProgramCallerAbiSeal& seal) {
    if(seal.observed())return false;
    const auto evaluated=evaluate_group_sites(program,facts,sites,true);
    if(!evaluated.valid||!evaluated.seal_attempted)return false;
    seal=evaluated.seal;
    return true;
}

bool write_lowir_facts_json(cxc::support::DumpOutput& output,const LowirFacts& facts,
                           const std::string& input_name) {
    FactJsonSink sink(output);
    return render_facts_json(sink,facts,input_name);
}
bool write_native_program_facts_json(cxc::support::DumpOutput& output,const lowir::Program& program,
    const LowirFacts& facts,const NativeProgramSites& sites,NativeProgramCallerAbiSeal* seal) {
    FactJsonSink sink(output);
    return render_facts_json(sink,facts,{},&program,&sites,seal);
}
bool finish_native_program_abi_json(cxc::support::DumpOutput& output,
        const NativeProgramCallerAbiSeal& seal,const NativeProgramSelectedAbiObservation& selected,
        const NativeProgramPhysicalAbiObservation& physical) {
    FactJsonSink sink(output);
    if(!write_report(sink,",\"selectedCallerAbi\":{\"sealed\":",seal.observed()?"true":"false",",\"sealFailure\":"))return false;
    if(seal.error){if(!quote(sink,seal.error))return false;}
    else if(!write_report(sink,"null"))return false;
    const auto first_parameter=[&](const NativeProgramCallerAbiFirstParameter& p) {
        return write_report(sink,"{\"pointerBytes\":",p.pointer_bytes,",\"pass\":",p.pass,",\"alias\":",p.alias,
            ",\"classes\":",p.classes,",\"objectBytes\":",p.object_bytes,
            ",\"defaultShape\":",p.default_shape?"true":"false",'}');
    };
    if(!write_report(sink,",\"firstParameterFailure\":"))return false;
    const auto& failed=seal.failed_first_parameter;
    if(failed.call==lowir::kNoId) {
        if(!write_report(sink,"null"))return false;
    }else if(!write_report(sink,"{\"slot\":",failed.slot,",\"callee\":",failed.callee,",\"call\":",failed.call,
             ",\"provider\":",failed.provider?"true":"false",",\"actual\":")||
             !first_parameter(failed.first_parameter)||!write_report(sink,'}'))return false;
    if(!write_report(sink,",\"observed\":",selected.observed()?"true":"false",",\"failure\":"))return false;
    if(selected.error){if(!quote(sink,selected.error))return false;}
    else if(!write_report(sink,"null"))return false;
    if(!write_report(sink,",\"caller\":")||!id_or_null(sink,selected.caller)||
       !write_report(sink,",\"calls\":",selected.calls,",\"providerCalls\":",selected.provider_calls,
        ",\"tagCalls\":",selected.tag_calls,",\"registerArguments\":",selected.register_arguments,
        ",\"stackBytes\":",selected.stack_bytes,",\"rows\":["))return false;
    for(unsigned i=0;i<selected.calls;++i) {
        const auto& r=selected.rows[i];const auto& x=r.site;
        if(i&&!write_report(sink,','))return false;
        if(!write_report(sink,"{\"slot\":",x.slot,",\"callee\":",x.callee,",\"call\":",x.call,
            ",\"signature\":",x.signature,",\"addressTemp\":",x.address,",\"resultTemp\":")||
           !id_or_null(sink,x.result)||!write_report(sink,",\"provider\":",x.provider?"true":"false",
            ",\"valueBits\":",x.value,",\"mirInstruction\":",r.mir_instruction,",\"argumentMask\":",r.argument_mask,
            ",\"stackBytes\":",r.stack_bytes,",\"returnType\":",r.return_type,
            ",\"returnRegister\":",r.return_register,",\"returnParts\":",r.return_parts,
            ",\"firstParameter\":")||!first_parameter(x.first_parameter)||!write_report(sink,'}'))return false;
    }
    if(!write_report(sink,"]},\"physicalCallerAbi\":{\"observed\":",physical.observed()?"true":"false",",\"failure\":"))return false;
    if(physical.observed()){if(!write_report(sink,"null"))return false;}
    else if(!quote(sink,physical.error))return false;
    if(!write_report(sink,",\"genericFunctions\":",physical.generic_functions,",\"genericInstructions\":",physical.generic_instructions,
        ",\"genericBytes\":",physical.generic_bytes,",\"genericBranches\":",physical.generic_branches,
        ",\"genericRelocations\":",physical.generic_relocations,",\"frameBytes\":",physical.frame_bytes,
        ",\"owners\":",physical.owners,",\"calls\":",physical.calls,",\"registerArguments\":",physical.register_arguments,
        ",\"stackArguments\":",physical.stack_arguments,",\"reads\":",physical.reads,",\"tagTests\":",physical.tag_tests,
        ",\"callerBytes\":",physical.caller_bytes,",\"callerInstructions\":",physical.caller_instructions,
        ",\"tagBytes\":",physical.tag_bytes,",\"tagInstructions\":",physical.tag_instructions,
        ",\"callRelocations\":",physical.call_relocations,",\"slots\":["))return false;
    for(unsigned i=0;i<physical.owners;++i) {
        if(i&&!write_report(sink,','))return false;
        const auto& x=physical.slots[i];
        if(!write_report(sink,"{\"slot\":",x.slot,",\"frameOffset\":",x.frame_offset,
            ",\"providerCallOffset\":",x.provider_call_offset,",\"tagCallOffset\":",x.tag_call_offset,
            ",\"reads\":",x.reads,'}'))return false;
    }
    if(!write_report(sink,"]},\"normalCallerScalarControl\":{\"sealed\":",seal.control.observed()?"true":"false",
        ",\"sealFailure\":"))return false;
    if(seal.control.error){if(!quote(sink,seal.control.error))return false;}
    else if(!write_report(sink,"null"))return false;
    const auto& control=physical.control;
    if(!write_report(sink,",\"observed\":",control.observed()?"true":"false",",\"failure\":"))return false;
    if(control.error){if(!quote(sink,control.error))return false;}
    else if(!write_report(sink,"null"))return false;
    if(!write_report(sink,",\"hypotheses\":",control.hypotheses,",\"lowirNodes\":",control.lowir_nodes,
        ",\"machineNodes\":",control.machine_nodes,",\"predicates\":",control.predicates,
        ",\"events\":",control.events,",\"returns\":",control.returns,"},\"normalProviderMachine\":{\"sealed\":",
        seal.provider_machine.observed()?"true":"false",",\"sealFailure\":"))return false;
    if(seal.provider_machine.error){if(!quote(sink,seal.provider_machine.error))return false;}
    else if(!write_report(sink,"null"))return false;
    const auto& provider_machine=physical.provider_machine;
    if(!write_report(sink,",\"observed\":",provider_machine.observed()?"true":"false",",\"failure\":"))return false;
    if(provider_machine.error){if(!quote(sink,provider_machine.error))return false;}
    else if(!write_report(sink,"null"))return false;
    if(!write_report(sink,",\"functions\":",provider_machine.functions,",\"instructions\":",provider_machine.instructions,
        ",\"bytes\":",provider_machine.bytes,",\"stores\":",provider_machine.stores,",\"returns\":",provider_machine.returns,
        ",\"destinationEchoes\":",provider_machine.echoes,
        ",\"destructorChecks\":",provider_machine.destructors,",\"callerRelocations\":",provider_machine.caller_relocations,
        ",\"definitions\":",provider_machine.definitions,",\"layoutElfPending\":true,\"finalAdmission\":false,\"providers\":["))return false;
    for(unsigned i=0;i<seal.provider_machine.providers;++i) {
        const auto& row=seal.provider_machine.rows[i];
        if(i&&!write_report(sink,','))return false;
        if(!write_report(sink,"{\"symbol\":",row.symbol,",\"return\":",row.returned,",\"lastStore\":",row.last_store,
            ",\"errorAlternative\":",row.error?"true":"false",",\"enumBits\":",row.enum_bits,
            ",\"stores\":",row.stores,",\"destructorChecks\":",row.destructors,'}'))return false;
    }
    if(!write_report(sink,"]},\"normalProviderLayoutElf\":{\"sealed\":",seal.layout.observed()?"true":"false",",\"sealFailure\":"))return false;
    if(seal.layout.error){if(!quote(sink,seal.layout.error))return false;}
    else if(!write_report(sink,"null"))return false;
    const auto& elf=physical.layout_elf;
    if(!write_report(sink,",\"observed\":",elf.observed()?"true":"false",",\"failure\":"))return false;
    if(elf.observed()){if(!write_report(sink,"null"))return false;}
    else if(!quote(sink,elf.error))return false;
    if(!write_report(sink,",\"sourceSymbol\":")||!id_or_null(sink,seal.layout.symbol)||
       !write_report(sink,",\"placedObjectSymbol\":")||!id_or_null(sink,elf.placed_object_symbol)||
       !write_report(sink,",\"decodedObjectSymbol\":")||!id_or_null(sink,elf.decoded_object_symbol)||
       !write_report(sink,",\"placedItems\":",elf.placed_items,",\"placedBytes\":",elf.placed_bytes,
        ",\"placedAlignment\":",elf.placed_alignment,",\"decodedItems\":",elf.decoded_items,
        ",\"decodedBytes\":",elf.decoded_bytes,",\"decodedAlignment\":",elf.decoded_alignment,
        ",\"roundtrips\":",elf.roundtrips,",\"elfBytes\":",elf.elf_bytes,",\"groupChecks\":",elf.group_checks,
        ",\"decodedFunctions\":",elf.decoded_functions,",\"imageReused\":",elf.image_reused?"true":"false",
        ",\"finalAdmission\":false},\"normalProgramEntryAbi\":{\"observed\":",physical.entry_abi.observed()?"true":"false",",\"failure\":"))return false;
    const auto& entry=physical.entry_abi;
    if(entry.error){if(!quote(sink,entry.error))return false;}
    else if(!write_report(sink,"null"))return false;
    if(!write_report(sink,",\"attempts\":",entry.attempts,",\"definitions\":",entry.definitions,
        ",\"parameters\":",entry.parameters,",\"returns\":",entry.returns,",\"directCalls\":",entry.direct_calls,
        ",\"mirInstructions\":",entry.mir_instructions,",\"placedDecoded\":",entry.placed_decoded,
        ",\"hiddenResultEchoUnproved\":",entry.hidden_result_echo_unproved,
        ",\"hiddenResultEchoObserved\":",entry.hidden_result_echo_observed,
        ",\"generalAbiPending\":",physical.target_abi.observed()?"false":"true",
        ",\"outsideScopeGeneralAbiPending\":true,\"finalAdmission\":false,\"rows\":["))return false;
    for(unsigned i=0;i<entry.attempts&&i<entry.rows.size();++i) {
        const auto& x=entry.rows[i];
        const char* role=x.role==NativeProgramEntryRole::provider?"provider":x.role==NativeProgramEntryRole::tag?"tag":
            x.role==NativeProgramEntryRole::caller?"caller":"none";
        if(i&&!write_report(sink,','))return false;
        if(!write_report(sink,"{\"symbol\":")||!id_or_null(sink,x.symbol)||
           !write_report(sink,",\"signature\":")||!id_or_null(sink,x.signature)||
           !write_report(sink,",\"role\":")||!quote(sink,role)||
           !write_report(sink,",\"observed\":",x.observed()?"true":"false",",\"failure\":"))return false;
        if(x.error){if(!quote(sink,x.error))return false;}
        else if(!write_report(sink,"null"))return false;
        if(!write_report(sink,",\"linkage\":",x.linkage,",\"binding\":",x.binding,",\"visibility\":",x.visibility,
            ",\"unwind\":",x.unwind,",\"parameters\":["))return false;
        for(unsigned j=0;j<x.parameters;++j) {
            const auto& p=x.params[j];if(j&&!write_report(sink,','))return false;
            if(!write_report(sink,"{\"type\":",p.type,",\"width\":",p.width,",\"reg\":",p.reg,
                ",\"pass\":",p.pass,",\"alias\":",p.alias,",\"objectBytes\":",p.object_bytes,",\"stack\":",p.stack,'}'))return false;
        }
        if(!write_report(sink,"],\"returnType\":",x.return_type,",\"returnParts\":",x.return_parts,
            ",\"returnRegister\":",x.return_register,",\"frameBytes\":",x.frame_bytes,",\"preserveMask\":",x.preserve_mask,
            ",\"omitFramePointer\":",x.omit_frame_pointer?"true":"false",",\"hiddenResultEcho\":",x.hidden_result_echo?"true":"false",",\"returns\":",x.returns,
            ",\"directCalls\":",x.direct_calls,",\"mirInstructions\":",x.mir_instructions,",\"placedSymbol\":")||
           !id_or_null(sink,x.placed_symbol)||!write_report(sink,",\"decodedSymbol\":")||!id_or_null(sink,x.decoded_symbol)||
           !write_report(sink,",\"section\":",x.section,",\"offset\":",x.offset,",\"size\":",x.size,'}'))return false;
    }
    const auto& target_abi=physical.target_abi;
    if(!write_report(sink,"]},\"normalProgramTargetAbi\":{\"observed\":",target_abi.observed()?"true":"false",
        ",\"failure\":"))return false;
    if(target_abi.error){if(!quote(sink,target_abi.error))return false;}
    else if(!write_report(sink,"null"))return false;
    if(!write_report(sink,",\"caller\":")||!id_or_null(sink,target_abi.caller)||
       !write_report(sink,",\"definitions\":",target_abi.definitions,",\"parameters\":",target_abi.parameters,
        ",\"returns\":",target_abi.returns,",\"calls\":",target_abi.calls,",\"registerArguments\":",target_abi.register_arguments,
        ",\"alignedCalls\":",target_abi.aligned_calls,",\"preservedFrames\":",target_abi.preserved_frames,
        ",\"hiddenResultEchoes\":",target_abi.echoes,",\"symbolIdentities\":",target_abi.symbol_identities,
        ",\"decodedIdentities\":",target_abi.decoded_identities,
        ",\"outsideScopeGeneralAbiPending\":true,\"finalAdmission\":false,\"rows\":["))return false;
    for(unsigned i=0;i<target_abi.calls;++i) {
        const auto& x=target_abi.rows[i];if(i&&!write_report(sink,','))return false;
        if(!write_report(sink,"{\"call\":",x.call,",\"callee\":",x.callee,",\"signature\":",x.signature,
            ",\"slot\":",x.slot,",\"mirInstruction\":",x.mir_instruction,",\"placedSymbol\":",x.placed,
            ",\"decodedSymbol\":",x.decoded,",\"offset\":",x.offset,",\"argumentMask\":",x.argument_mask,
            ",\"stackBytes\":",x.stack_bytes,",\"physicalReturnRegister\":",x.physical_return_register,
            ",\"provider\":",x.provider?"true":"false",",\"stackAligned\":",x.stack_aligned?"true":"false",'}'))return false;
    }
    if(!write_report(sink,"]},\"formalProof\":{\"schema\":"))return false;
    const auto proof=observe_native_formal_proof(seal,selected,physical);
    if(!quote(sink,std::string(native_formal_schema))||!write_report(sink,",\"scope\":")||!quote(sink,std::string(native_formal_scope))||
        !write_report(sink,",\"status\":")||!quote(sink,std::string(formal::name(proof.status)))||
        !write_report(sink,",\"finalAdmission\":false,\"obligations\":["))return false;
    for(unsigned i=0;i<proof.obligations.size();++i) {
        const auto& obligation=proof.obligations[i];
        if(i&&!write_report(sink,','))return false;
        if(!write_report(sink,"{\"id\":")||!quote(sink,std::string(obligation.id))||
           !write_report(sink,",\"state\":")||!quote(sink,std::string(formal::name(obligation.state)))||
           !write_report(sink,",\"reason\":"))return false;
        if(obligation.reason.empty()){if(!write_report(sink,"null"))return false;}
        else if(!quote(sink,obligation.reason))return false;
        if(!write_report(sink,'}'))return false;
    }
    // Actual producer registry metadata, not an imported proof certificate.
    if(!write_report(sink,"],\"ruleGraph\":{\"schema\":")||
       !quote(sink,std::string(formal::native_rule_graph_schema))||
       !write_report(sink,",\"scope\":")||!quote(sink,std::string(formal::native_expected_scope))||
       !write_report(sink,",\"registryRevision\":",formal::native_rule_registry_revision,",\"rules\":["))return false;
    const auto labels=[&](formal::Mask mask,const auto& names) {
        bool first=true;
        if(!write_report(sink,'['))return false;
        for(unsigned i=0;i<names.size();++i)if(mask&(formal::Mask(1)<<i)) {
            if(!first&&!write_report(sink,','))return false;
            if(!quote(sink,std::string(names[i])))return false;first=false;
        }
        return write_report(sink,']');
    };
    for(unsigned i=0;i<formal::native_expected_rule_registry.size();++i) {
        const auto& r=formal::native_expected_rule_registry[i];
        if(i&&!write_report(sink,','))return false;
        if(!write_report(sink,"{\"id\":")||!quote(sink,std::string(formal::rule_id(r.id)))||
           !write_report(sink,",\"implementation\":")||!quote(sink,std::string(formal::name(r.implementation)))||
           !write_report(sink,",\"prerequisites\":")||!labels(r.prerequisites,formal::rule_ids)||
           !write_report(sink,",\"requirements\":")||!labels(r.requirements,formal::evidence_ids)||
           !write_report(sink,",\"invalidatedBy\":")||!labels(r.invalidated_by,formal::revision_ids)||
           !write_report(sink,",\"diagnostics\":["))return false;
        bool first=true;
        for(unsigned j=0;j<formal::diagnostic_categories.size();++j)if(r.diagnostics&(formal::Mask(1)<<j)) {
            if(!first&&!write_report(sink,','))return false;
            if(!quote(sink,std::string(formal::diagnostic_categories[j].code)))return false;first=false;
        }
        if(!write_report(sink,"]}"))return false;
    }
    if(!write_report(sink,"],\"diagnosticCategories\":["))return false;
    for(unsigned i=0;i<formal::diagnostic_categories.size();++i) {
        const auto& category=formal::diagnostic_categories[i];
        if(i&&!write_report(sink,','))return false;
        if(!write_report(sink,"{\"code\":")||!quote(sink,std::string(category.code))||
           !write_report(sink,",\"category\":")||!quote(sink,std::string(category.category))||
           !write_report(sink,",\"meaning\":")||!quote(sink,std::string(category.meaning))||
           !write_report(sink,'}'))return false;
    }
    return write_report(sink,"]}}}\n")&&sink.good();
}
bool write_lowir_facts_json(std::string& output,std::size_t maximum_bytes,
                           const LowirFacts& facts,const std::string& input_name) {
    // Only publish a complete owned JSON document. A bounded refusal or
    // actual allocation failure preserves the caller's prior string.
    try {
        std::string staged;
        FactJsonSink sink(staged,maximum_bytes);
        if(!render_facts_json(sink,facts,input_name)) return false;
        output=std::move(staged);return true;
    } catch(const std::bad_alloc&) { return false; }
      catch(const std::length_error&) { return false; }
}

} } // namespace cxc::gpu_compile
