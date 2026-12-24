#include "lowir_facts.hpp"
#include "index_range_batch.hpp"
#include "native_strict_lifetime_policy.hpp"
#include <algorithm>
#include <limits>
#include <ostream>
#include <stdexcept>
#include <set>
#include <tuple>

namespace cxc { namespace gpu_compile {
namespace {
void completed(FactStage& stage,Device used,bool has_work=true) {
    stage.state=has_work?FactState::computed:FactState::empty;
    stage.used=used; stage.completed=has_work;
    stage.fallback=has_work && stage.requested==Device::automatic && used==Device::cpu;
    if (stage.fallback) stage.message=gpu_backend_built()
        ? "automatic stage dispatch selected the CPU implementation"
        : "CUDA backend was not built; automatic stage dispatch selected CPU";
}
void finish_status(LowirFacts& result,const FactStage& stage) {
    if (stage.state==FactState::error) result.ok=false;
    if (stage.state==FactState::error || stage.state==FactState::unsupported) result.complete=false;
}
void collect_unreachable_source(const lowir::Program& program,const lowir::FunctionBody& body,
                                LowirFunctionFacts& facts) {
    using Point=std::tuple<std::uint32_t,std::uint32_t,std::uint32_t>;
    auto point=[](const lowir::DebugLocation& location) {
        return Point{location.file,location.line,location.column};
    };
    if(facts.cfg.block_ids.size()!=facts.reachability.reachable.size()) return;
    std::set<Point> live_points;
    std::vector<UnreachableSource> candidates;
    for(std::size_t dense=0;dense<facts.cfg.block_ids.size();++dense) {
        const auto block_id=facts.cfg.block_ids[dense];
        if(block_id>=body.blocks.size()) continue;
        const auto& block=body.blocks[block_id];
        auto id=block.first;
        for(std::size_t remaining=body.instructions.size();remaining && id<body.instructions.size();--remaining) {
            const auto& instruction=body.instructions[id];
            if(instruction.location && instruction.location<=body.locations.size()) {
                const auto location=body.location_of(instruction);
                if(location.file && location.file<program.names.size() && location.line && location.column) {
                    if(facts.reachability.reachable[dense]) live_points.insert(point(location));
                    else candidates.push_back({block_id,id,location,program.spelling(location.file)});
                }
            }
            if(id==block.last) break;
            id=instruction.next;
        }
    }
    std::set<Point> emitted;
    for(auto& item:candidates) {
        const auto key=point(item.location);
        if(!live_points.count(key) && emitted.insert(key).second && !item.source_file.empty())
            facts.unreachable_source.push_back(std::move(item));
    }
}
void add_type(LowIrTypeColumns& columns,lowir::Type type,LowIrValueSource source,std::uint32_t index,lowir::InstId definition) {
    const auto bytes=lowir::storage_bytes(type);
    const auto scalar_width=type.is_object()?0:static_cast<std::uint32_t>(bytes);
    columns.append({type.kind(),scalar_width,lowir::data_alignment(type),type.is_object()?bytes:0,source,index,definition});
}
void type_columns(const lowir::Program& program,const lowir::Function& function,LowirFunctionFacts& facts) {
    const auto& body=*function.body;
    for (std::size_t i=0;i<body.temps.size();++i)
        add_type(facts.types,body.temps[i].type,LowIrValueSource::temporary,static_cast<std::uint32_t>(i),body.temps[i].def);
    for (std::size_t i=0;i<body.slots.size();++i)
        add_type(facts.types,body.slots[i].type,LowIrValueSource::slot,static_cast<std::uint32_t>(i),lowir::kNoId);
    if (function.signature>=program.signatures.size()) { facts.type_error="function signature is unavailable"; return; }
    const auto& signature=program.signatures[function.signature];
    if (signature.first_parameter>program.parameters.size() || signature.parameter_count>program.parameters.size()-signature.first_parameter) {
        facts.type_error="signature parameter range is unavailable"; return;
    }
    for (std::uint32_t i=0;i<signature.parameter_count;++i)
        add_type(facts.types,program.parameters[signature.first_parameter+i].type,LowIrValueSource::parameter,i,lowir::kNoId);
    add_type(facts.types,signature.result,LowIrValueSource::result,0,lowir::kNoId);
}
const char* device_name(Device device) { return device==Device::cpu?"cpu":device==Device::gpu?"gpu":"auto"; }
const char* state_name(FactState state) {
    switch(state) { case FactState::computed:return "computed"; case FactState::empty:return "empty"; case FactState::unsupported:return "unsupported"; case FactState::error:return "error"; }
    return "error";
}
void quote(std::ostream& output,const std::string& text) {
    static const char hex[]="0123456789abcdef"; output<<'"';
    for (unsigned char ch:text) {
        if (ch=='"') output<<"\\\""; else if (ch=='\\') output<<"\\\\";
        else if (ch=='\n') output<<"\\n"; else if (ch=='\r') output<<"\\r"; else if (ch=='\t') output<<"\\t";
        else if (ch<0x20) output<<"\\u00"<<hex[ch>>4]<<hex[ch&15]; else output<<char(ch);
    }
    output<<'"';
}
template<class T> void numbers(std::ostream& output,const std::vector<T>& values) {
    output<<'[';
    for (std::size_t i=0;i<values.size();++i) { if(i) output<<','; output<<static_cast<std::uint64_t>(values[i]); }
    output<<']';
}
void id_or_null(std::ostream& output,std::uint32_t id) { if(id==lowir::kNoId) output<<"null"; else output<<id; }
void stage_fields(std::ostream& output,const FactStage& stage) {
    output<<"\"status\":"; quote(output,state_name(stage.state)); output<<",\"requested\":"; quote(output,device_name(stage.requested));
    output<<",\"device\":"; if(stage.completed) quote(output,device_name(stage.used)); else output<<"null";
    output<<",\"attempted\":"<<(stage.attempted?"true":"false")<<",\"completed\":"<<(stage.completed?"true":"false")<<",\"fallback\":"<<(stage.fallback?"true":"false");
    if(!stage.message.empty()) { output<<",\"message\":"; quote(output,stage.message); }
}
const char* source_name(LowIrValueSource source) {
    switch(source) { case LowIrValueSource::temporary:return "temporary"; case LowIrValueSource::slot:return "slot"; case LowIrValueSource::parameter:return "parameter"; case LowIrValueSource::result:return "result"; }
    return "unknown";
}
const char* fold_status(FoldStatus status) { return status==FoldStatus::folded?"folded":status==FoldStatus::overflow?"overflow":"invalid"; }
void effect_domain_json(std::ostream& output,const LowirEffectDomain& effect) {
    output<<"{\"observedLocalReads\":"<<(effect.local_reads?"true":"false")
        <<",\"observedLocalWrites\":"<<(effect.local_writes?"true":"false")
        <<",\"mayReadNonlocalMemory\":"<<(effect.nonlocal_reads?"true":"false")
        <<",\"mayWriteNonlocalMemory\":"<<(effect.nonlocal_writes?"true":"false")
        <<",\"hasCalls\":"<<(effect.calls?"true":"false")
        <<",\"mayUnwind\":"<<(effect.may_unwind?"true":"false")
        <<",\"mayHaveAtomicOperations\":"<<(effect.atomics?"true":"false")
        <<",\"hasExplicitThrow\":"<<(effect.explicit_throw?"true":"false")
        <<",\"hasExplicitResume\":"<<(effect.explicit_resume?"true":"false")
        <<",\"hasDeclaredNoReturnCall\":"<<(effect.declared_noreturn_call?"true":"false")<<'}';
}
void effect_counts_json(std::ostream& output,const LowirEffectSummary& effect) {
    output<<"{\"localReads\":"<<effect.local_reads<<",\"localWrites\":"<<effect.local_writes
        <<",\"unknownReads\":"<<effect.unknown_reads<<",\"unknownWrites\":"<<effect.unknown_writes
        <<",\"calls\":"<<effect.calls<<",\"unknownCalls\":"<<effect.unknown_calls
        <<",\"atomicOperations\":"<<effect.atomic_operations<<",\"mayUnwindCalls\":"<<effect.may_unwind_calls<<'}';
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
}

LowirFacts analyze_lowir_facts(const lowir::Program& program,Device requested,std::uint32_t maximum_rounds) {
    if(maximum_rounds==0) throw std::invalid_argument("LowIR facts maximum_rounds must be positive");
    LowirFacts result; result.target=program.target; result.requested=requested;
    result.call_graph=build_lowir_call_graph(program);
    for(lowir::SymbolId symbol=0;symbol<program.symbols.size();++symbol) {
        const auto& entry=program.symbols[symbol];
        if(entry.kind!=lowir::SymbolKind::FunctionDefinition) continue;
        LowirFunctionFacts facts; facts.symbol=symbol; facts.name=program.spelling(entry.name);
        facts.object_name=entry.metadata.object?program.spelling(entry.metadata.object):facts.name;
        facts.cfg_stage.requested=facts.use_def_stage.requested=facts.fold_stage.requested=facts.dominance_stage.requested=facts.init_stage.requested=facts.liveness_stage.requested=facts.pointer_origin_stage.requested=facts.constprop_stage.requested=requested;
        if(entry.detail>=program.functions.size() || !program.functions[entry.detail].body) {
            facts.cfg_stage.message=facts.use_def_stage.message=facts.fold_stage.message=facts.liveness_stage.message=facts.pointer_origin_stage.message=facts.constprop_stage.message="function body is unavailable";
            facts.type_error="function body is unavailable";
            result.complete=false; result.functions.push_back(std::move(facts)); continue;
        }
        const auto& function=program.functions[entry.detail]; const auto& body=*function.body;
        facts.signature=function.signature; facts.location=function.location;
        if(function.location.file) facts.source_file=program.spelling(function.location.file);
        const auto cfg=lower_cfg(body);
        if(!cfg) facts.cfg_stage.message=cfg.error;
        else {
            facts.cfg=cfg.value;
            facts.cfg_stage.attempted=true;
            const auto reachable=reachability(facts.cfg.predecessor_offsets,facts.cfg.predecessors,{facts.cfg.entry},requested,maximum_rounds);
            if(!reachable) { facts.cfg_stage.state=FactState::error; facts.cfg_stage.message=reachable.error; }
            else {
                facts.reachability=reachable.value; completed(facts.cfg_stage,reachable.used);
                collect_unreachable_source(program,body,facts);
            }
        }
        if (cfg && !facts.cfg.block_ids.empty() && facts.cfg.block_ids.size() <= kMaximumDominatorNodes) {
            facts.dominance_stage.attempted = true;
            auto dom = dominators(facts.cfg.predecessor_offsets, facts.cfg.predecessors, {facts.cfg.entry}, requested);
            if (dom) { facts.dominance = std::move(dom.value); completed(facts.dominance_stage,dom.used); }
            else { facts.dominance_stage.state=FactState::error; facts.dominance_stage.message=dom.error; }
        } else facts.dominance_stage.message = cfg ? "CFG is empty or exceeds the bounded dominance stage" : cfg.error;
        // Loop and PHI transfer planning consumes host CFG metadata after
        // device dominance facts have been returned. These stages are CPU-owned.
        if(facts.dominance_stage.state==FactState::computed) {
            facts.loop_stage.attempted=true;
            facts.loops=lowir_loops(facts.cfg,facts.dominance);
            if(facts.loops.ok) completed(facts.loop_stage,Device::cpu,!facts.loops.loops.empty()||!facts.loops.irreducible_regions.empty());
            else { facts.loop_stage.state=FactState::error;facts.loop_stage.message=facts.loops.diagnostic; }
        } else facts.loop_stage.message="Dominance facts unavailable";
        if(cfg) {
            facts.phi_stage.attempted=true;
            facts.phi_edges=lower_critical_edges(body);
            if(facts.phi_edges)completed(facts.phi_stage,Device::cpu,!facts.phi_edges.edges.empty());
            else {facts.phi_stage.state=FactState::error;facts.phi_stage.message=facts.phi_edges.diagnostic;}
        } else facts.phi_stage.message=cfg.error;
        if (cfg && !facts.cfg.block_ids.empty() && facts.cfg.block_ids.size() <= 4096) {
            facts.postdominance_stage.attempted = true;
            facts.control_dependence_stage.attempted = true;
            facts.postdominance = lowir_postdominators(facts.cfg);
            facts.control_dependence = lowir_control_dependence(facts.cfg);
            if (facts.postdominance.ok) completed(facts.postdominance_stage, Device::cpu);
            else {
                facts.postdominance_stage.state = FactState::error;
                facts.postdominance_stage.message = facts.postdominance.diagnostic;
            }
            if (facts.control_dependence.ok) completed(facts.control_dependence_stage, Device::cpu);
            else {
                facts.control_dependence_stage.state = FactState::error;
                facts.control_dependence_stage.message = facts.control_dependence.diagnostic;
            }
        } else {
            facts.postdominance_stage.message = cfg ? "CFG empty or exceeds host analysis bounds" : cfg.error;
            facts.control_dependence_stage.message = facts.postdominance_stage.message;
        }
        if (!cfg) facts.liveness_stage.message = cfg.error;
        else if (body.temps.empty()) completed(facts.liveness_stage, Device::cpu, false);
        else {
            facts.liveness_stage.attempted = true;
            auto liveness = analyze_lowir_liveness(body, requested, maximum_rounds);
            if (liveness) {
                facts.liveness = std::move(liveness.value);
                completed(facts.liveness_stage, liveness.used);
            } else {
                facts.liveness_stage.state = liveness.error.find("unsupported") == std::string::npos ? FactState::error : FactState::unsupported;
                facts.liveness_stage.message = liveness.error;
            }
        }
        if (!cfg) facts.pointer_origin_stage.message = cfg.error;
        else if (body.temps.empty()) completed(facts.pointer_origin_stage, Device::cpu, false);
        else {
            facts.pointer_origin_stage.attempted = true;
            auto origins = analyze_lowir_pointer_origins(body, requested, maximum_rounds);
            if (origins) {
                facts.pointer_origins = std::move(origins.value);
                facts.pointer_dereferences=lowir_pointer_dereferences(body,facts.pointer_origins);
                for(auto& observation:facts.pointer_dereferences)
                    if(observation.location.file && observation.location.file<program.names.size())
                        observation.source_file=program.spelling(observation.location.file);
                completed(facts.pointer_origin_stage, origins.used, !facts.pointer_origins.rows.empty());
            } else {
                facts.pointer_origin_stage.state = origins.error.find("unsupported") == std::string::npos ? FactState::error : FactState::unsupported;
                facts.pointer_origin_stage.message = origins.error;
            }
        }
        facts.nullness_stage.requested=requested;
        facts.nullness_stage.attempted=true;
        auto nullness=analyze_lowir_pointer_nullness(body,requested,maximum_rounds);
        if(nullness) {
            facts.nullness=std::move(nullness.value);
            completed(facts.nullness_stage,nullness.used,!facts.nullness.rows.empty());
        } else {
            facts.nullness_stage.state=FactState::unsupported;
            facts.nullness_stage.message=nullness.error;
        }
        facts.pointer_alignment=analyze_lowir_pointer_alignment(body);
        facts.stack_epochs=lowir_stack_epoch_accesses(body);
        facts.stack_lifetime_stage.requested=requested;
        facts.stack_lifetime_stage.attempted=true;
        auto lifetime=analyze_lowir_stack_lifetimes(body,facts.pointer_origins,requested,maximum_rounds);
        if(lifetime) {
            facts.stack_lifetime=std::move(lifetime.value);
            for(auto& row:facts.stack_lifetime.observations)
                if(row.location.file && row.location.file<program.names.size())
                    row.source_file=program.spelling(row.location.file);
            completed(facts.stack_lifetime_stage,lifetime.used);
            if(!facts.stack_lifetime.unsupported.empty()) result.complete=false;
        } else {
            facts.stack_lifetime_stage.state=FactState::error;
            facts.stack_lifetime_stage.message=lifetime.error;
        }
        facts.local=collect_local_instruction_facts(program,body,facts.pointer_origins);
        std::vector<LocalStoreBlockOrder> local_orders;
        for(auto block_id:body.layout) {
            if(block_id>=body.blocks.size())continue;
            const auto& block=body.blocks[block_id];
            LocalStoreBlockOrder order;order.block=block_id;
            auto inst=block.first;
            for(auto remaining=body.instructions.size();remaining && inst<body.instructions.size();--remaining) {
                order.instructions.push_back(inst);
                if(inst==block.last)break;
                inst=body.instructions[inst].next;
            }
            local_orders.push_back(std::move(order));
        }
        facts.local_store_liveness=observe_local_store_liveness(facts.pointer_origins,facts.local,local_orders);
        facts.effect_summary=lowir_effect_summary(body,facts.local);
        std::vector<LowirLocalAliasPairInput> pairs;
        const auto& pointers=facts.pointer_origins.rows;
        for(std::size_t i=0;i<pointers.size()&&pairs.size()<=4096;++i)
            for(std::size_t j=i+1;j<pointers.size()&&pairs.size()<=4096;++j)
                pairs.push_back({pointers[i].temp,pointers[j].temp});
        facts.alias_pairs=analyze_lowir_local_alias_pairs(facts.pointer_origins,pairs,4096);
        facts.atomics=collect_lowir_atomic_order_facts(body);
        std::vector<LowirAtomicAddress> atomic_addresses;
        for(const auto& atomic:facts.atomics) {
            if(atomic.instruction>=body.instructions.size())continue;
            const auto& inst=body.instructions[atomic.instruction];
            if(inst.ops[0].is(lowir::ValueKind::Temp)) atomic_addresses.push_back({atomic.instruction,inst.ops[0].index});
        }
        facts.release_acquire=collect_lowir_release_acquire_candidates(facts.atomics,atomic_addresses,facts.pointer_origins,4096);
        facts.mixed_atomic=collect_lowir_mixed_atomic_accesses(facts.atomics,atomic_addresses,facts.local,facts.pointer_origins,4096);
        facts.return_origins=lowir_return_pointer_origins(body,facts.pointer_origins);
        facts.stack_address_stores=lowir_stack_address_stores(body,facts.pointer_origins);
        facts.copy_lifetime_effects=observe_lowir_copy_lifetime_effects(program,body,facts.pointer_origins,facts.local);
        facts.null_branch_edges=lowir_null_branch_refinements(body);
        facts.eh_regions=collect_lowir_eh_regions(body);
        facts.induction=lowir_induction_facts(body,facts.cfg,facts.loops);
        facts.loop_invariants=lowir_loop_invariants(body,facts.cfg,facts.loops);
        facts.memory_copies=lowir_memory_copy_facts(body,facts.pointer_origins);
        facts.transfer_overlaps=observe_lowir_memory_transfer_overlaps(body,facts.pointer_origins);
        facts.memory_initialization=observe_lowir_memory_initialization_copies(program,body,
            facts.pointer_origins,facts.local);
        for(auto& row:facts.memory_initialization)
            if(row.location.file && row.location.file<program.names.size())
                row.source_file=program.spelling(row.location.file);
        facts.schedule=lowir_block_schedule(body);
        facts.memory_ranges=analyze_lowir_memory_access_ranges(facts.pointer_origins,
            facts.pointer_dereferences,facts.local.accesses);
        facts.slot_overlaps=adjacent_lowir_slot_overlaps(facts.memory_ranges,4096);
        std::set<lowir::InstId> located;
        for(const auto& range:facts.memory_ranges)located.insert(range.instruction);
        for(const auto& store:facts.local_store_liveness.stores)located.insert(store.store);
        for(const auto& row:facts.return_origins)located.insert(row.instruction);
        for(const auto& row:facts.stack_address_stores)located.insert(row.instruction);
        for(const auto& row:facts.copy_lifetime_effects)located.insert(row.instruction);
        for(const auto id:located) {
            if(id>=body.instructions.size())continue;
            const auto& instruction=body.instructions[id];
            if(!instruction.location || instruction.location>body.locations.size())continue;
            auto location=body.location_of(instruction);
            if(!location.present() || !location.file || location.file>=program.names.size())continue;
            facts.instruction_sources.push_back({id,location,program.spelling(location.file)});
        }
        if(facts.phi_edges) facts.phi_copies=plan_phi_parallel_copies(facts.phi_edges,
            [](const lowir::Value& value)->std::optional<lowir::TempId>{
                if(value.is(lowir::ValueKind::Temp))return value.index;
                return std::nullopt;
            });
        if (body.slots.empty()) completed(facts.init_stage, Device::cpu, false);
        else {
            facts.init_partitions=lower_slot_init_partitions(body);
            if(!facts.init_partitions.supported()) facts.init_stage.message=facts.init_partitions.unsupported;
            else {
                facts.init_stage.attempted=true;
                Device used=Device::cpu;
                for(const auto& partition:facts.init_partitions.partitions) {
                    auto solved=analyze_init_facts(partition,requested,maximum_rounds);
                    if(!solved) {
                        facts.init_stage.state=FactState::error; facts.init_stage.message=solved.error;
                        facts.partition_results.clear();
                        break;
                    }
                    if(solved.used==Device::gpu) used=Device::gpu;
                    facts.partition_results.push_back(std::move(solved.value));
                }
                if(facts.partition_results.size()==facts.init_partitions.partitions.size()) {
                    if(facts.init_partitions.partitions.size()==1) {
                        facts.init_input=facts.init_partitions.partitions.front();
                        facts.init=facts.partition_results.front();
                    }
                    facts.init_diagnostics=slot_init_partition_diagnostics(facts.init_partitions,facts.partition_results);
                    for(auto& diagnostic:facts.init_diagnostics) {
                        if(diagnostic.location.file && diagnostic.location.file<program.names.size())
                            diagnostic.source_file=program.spelling(diagnostic.location.file);
                        if(diagnostic.slot<body.slots.size()) {
                            const auto name=body.slots[diagnostic.slot].name;
                            if(name && name<program.names.size()) diagnostic.slot_name=program.spelling(name);
                        }
                    }
                    completed(facts.init_stage,used,!facts.partition_results.empty());
                    if(requested==Device::automatic)
                        facts.init_stage.fallback=std::any_of(facts.partition_results.begin(),facts.partition_results.end(),
                            [](const StrictFactsResult& p){return p.used==Device::cpu;});
                }
            }
        }
        auto uses=lower_use_def(body);
        if(!uses) facts.use_def_stage.message=uses.error;
        else {
            facts.use_def_input=std::move(uses.value);
            facts.unused_values=lowir_unused_pure_values(body,facts.use_def_input);
            if(facts.use_def_input.instruction_ids.empty()) {
                facts.use_def.use_offsets={0}; completed(facts.use_def_stage,Device::cpu,false);
            } else {
                facts.use_def_stage.attempted=true;
                const auto indexed=build_use_def(facts.use_def_input.input,facts.use_def_input.value_count,requested);
                if(!indexed) { facts.use_def_stage.state=FactState::error; facts.use_def_stage.message=indexed.error; }
                else { facts.use_def=indexed.value; completed(facts.use_def_stage,indexed.used); }
            }
        }
        if(facts.use_def_stage.state==FactState::computed && facts.liveness_stage.state==FactState::computed &&
            facts.pointer_origin_stage.state==FactState::computed) {
            facts.live_borrow_stage.requested=requested;
            facts.live_borrow_stage.attempted=true;
            const auto& index=facts.use_def_input;
            std::vector<std::size_t> dense(body.instructions.size(),std::numeric_limits<std::size_t>::max());
            for(std::size_t i=0;i<index.instruction_ids.size();++i) dense[index.instruction_ids[i]]=i;
            std::vector<LiveBorrowBlock> blocks;
            using lowir::Opcode;
            for(auto block:body.layout) {
                if(block>=body.blocks.size()) continue;
                LiveBorrowBlock mapped; mapped.block=block;
                for(auto id=body.blocks[block].first;id!=lowir::kNoId && id<body.instructions.size();id=body.instructions[id].next) {
                    const auto& inst=body.instructions[id];
                    LiveBorrowInstruction instruction; instruction.instruction=id;
                    const auto row=dense[id];
                    if(row<index.input.definitions.size() && index.input.operand_offsets.size()==index.input.definitions.size()+1) {
                        const auto definition=index.input.definitions[row];
                        if(definition!=use_def_unresolved) instruction.definitions.push_back(definition);
                        if(inst.op!=Opcode::Phi)
                            for(auto k=index.input.operand_offsets[row];k<index.input.operand_offsets[row+1];++k)
                                instruction.uses.push_back(index.input.operands[k]);
                        instruction.decoded=true;
                    }
                    instruction.call=inst.op==Opcode::Call;
                    for(const auto& access:facts.local.accesses)
                        if(access.instruction==id && access.access==PointerAccessKind::store)
                            instruction.writes.push_back({access.known_slot_base?LiveWriteKind::slot:
                                access.address_temp!=lowir::kNoId?LiveWriteKind::pointer:LiveWriteKind::unknown,
                                access.slot_id,access.address_temp});
                    if(inst.op==Opcode::Asm || inst.op==Opcode::AtomicStore || inst.op==Opcode::AtomicAddFetch ||
                        inst.op==Opcode::AtomicExchange || inst.op==Opcode::AtomicCompareExchange ||
                        inst.op==Opcode::CopyObject || inst.op==Opcode::ZeroInit || inst.op==Opcode::StackRestore ||
                        inst.op==Opcode::VaStart || inst.op==Opcode::VaArg || inst.op==Opcode::MemoryGrow)
                        instruction.writes.push_back({LiveWriteKind::unknown,lowir::kNoId,lowir::kNoId});
                    mapped.instructions.push_back(std::move(instruction));
                    if(id==body.blocks[block].last) break;
                }
                blocks.push_back(std::move(mapped));
            }
            facts.live_borrows=analyze_lowir_live_borrow_uses(body,facts.liveness,facts.pointer_origins,facts.local,blocks,requested);
            if(facts.live_borrows.status==LiveBorrowStatus::complete) {
                for(auto& row:facts.live_borrows.rows) {
                    row.location=body.location_of(body.instructions[row.instruction]);
                    if(row.location.file && row.location.file<program.names.size())
                        row.source_file=program.spelling(row.location.file);
                }
                completed(facts.live_borrow_stage,facts.live_borrows.used);
                facts.live_borrow_stage.fallback=requested==Device::automatic&&facts.live_borrows.used==Device::cpu;
            } else facts.live_borrow_stage.message=facts.live_borrows.error.empty()?"Live alias instruction representation or budget unsupported":facts.live_borrows.error;
        } else facts.live_borrow_stage.message="Liveness, use-def or pointer-origin facts unavailable";
        if(body.temps.empty()) completed(facts.constprop_stage,Device::cpu,false);
        else {
            facts.constprop_stage.attempted=true;
            facts.constprop=constprop_lowir(body,requested,maximum_rounds);
            if(!facts.constprop) {
                facts.constprop_stage.state=FactState::error; facts.constprop_stage.message=facts.constprop.error;
            } else {
                completed(facts.constprop_stage,facts.constprop.used);
                facts.constprop_stage.fallback=facts.constprop.fallback;
                if(!facts.constprop.converged) {
                    result.complete=false;
                    facts.constprop_stage.message="constant propagation reached its round limit";
                }
            }
        }
        facts.integer_faults=lowir_integer_faults(program,body,facts.constprop);
        facts.integer_faults_computed=true;
        if(facts.constprop) facts.branch_facts=lowir_branch_facts(body,facts.constprop);
        facts.affine_loop_bounds=lowir_affine_loop_bounds(body,facts.cfg,facts.loops,facts.induction,facts.constprop);
        facts.feasible_cfg_stage.requested=requested;
        if(facts.constprop && facts.constprop.converged) {
            facts.feasible_cfg_stage.attempted=true;
            facts.feasible_cfg=lowir_feasible_cfg(body,facts.constprop,requested,maximum_rounds);
            if(facts.feasible_cfg) completed(facts.feasible_cfg_stage,facts.feasible_cfg.used);
            else { facts.feasible_cfg_stage.state=FactState::error;facts.feasible_cfg_stage.message=facts.feasible_cfg.error; }
        } else facts.feasible_cfg_stage.message="Converged constant propagation unavailable";
        facts.value_intervals=lowir_value_intervals(body,facts.constprop,maximum_rounds);
        facts.known_bits=lowir_known_bits(body,maximum_rounds);
        facts.unsigned_branch_ranges=lowir_unsigned_branch_ranges(body,facts.constprop,facts.value_intervals);
        facts.signed_ranges=lowir_signed_ranges(body,facts.constprop,maximum_rounds,requested);
        facts.signed_branch_ranges=lowir_signed_branch_ranges(body,facts.constprop,facts.signed_ranges);
        std::vector<unsigned> term_widths;
        term_widths.reserve(facts.value_intervals.temps.size());
        for(const auto& interval:facts.value_intervals.temps)term_widths.push_back(interval.width);
        facts.branch_index_bounds=lowir_branch_index_bounds(program,body,facts.signed_ranges,
            facts.signed_branch_ranges,facts.unsigned_branch_ranges,term_widths);
        if(facts.phi_edges) {
            facts.phi_constants=lowir_phi_constants(facts.phi_edges,facts.constprop,[&](const lowir::Value& value) {
                PhiConstantOperand result;
                if(value.is(lowir::ValueKind::Temp)) { result.kind=PhiConstantOperand::Kind::temporary; result.temporary=value.index; }
                else if(value.is(lowir::ValueKind::Integer) && value.index<body.literals.size() && !body.literals[value.index].high) {
                    result.kind=PhiConstantOperand::Kind::literal;result.literal=body.literals[value.index].low;
                }
                return result;
            });
            for(auto& row:facts.phi_constants.observations) if(row.value) {
                const unsigned width=row.destination<facts.signed_ranges.temps.size()?facts.signed_ranges.temps[row.destination].width:0;
                const bool mismatched=row.status==PhiConstantStatus::propagated &&
                    (row.source_temporary>=facts.signed_ranges.temps.size() || facts.signed_ranges.temps[row.source_temporary].width!=width);
                if(!width || mismatched) { row.value.reset();row.status=PhiConstantStatus::unavailable; }
                else if(width<64) *row.value&=(std::uint64_t{1}<<width)-1;
            }
            std::vector<LowirPhiRangeIncoming> incoming;
            std::vector<LowirPhiRangeBranchEdge> edges;
            for(const auto& edge:facts.phi_edges.edges) {
                for(const auto& transfer:edge.transfers) {
                    if(transfer.destination>=body.temps.size())continue;
                    const auto def=body.temps[transfer.destination].def;
                    if(def>=body.instructions.size() || body.instructions[def].op!=lowir::Opcode::Phi)continue;
                    incoming.push_back({def,edge.predecessor,edge.successor,transfer.destination,
                        transfer.source.is(lowir::ValueKind::Temp)?transfer.source.index:lowir::kNoId});
                }
                if(edge.predecessor>=body.blocks.size())continue;
                const auto last=body.blocks[edge.predecessor].last;
                if(last>=body.instructions.size())continue;
                const auto& terminator=body.instructions[last];
                if(terminator.op!=lowir::Opcode::Branch)continue;
                for(unsigned arm=1;arm<=2;++arm)
                    if(terminator.ops[arm].is(lowir::ValueKind::Block) &&
                       terminator.ops[arm].index==edge.successor)
                        edges.push_back({last,edge.predecessor,edge.successor,arm==1});
            }
            facts.phi_edge_ranges=lowir_phi_edge_range_join(incoming,edges,facts.signed_ranges,
                facts.value_intervals,facts.signed_branch_ranges,facts.unsigned_branch_ranges);
        }
        facts.index_range_stage.requested=requested;
        facts.index_range_stage.attempted=true;
        auto index_batch=lowir_index_ranges_on(program,body,facts.signed_ranges,requested);
        if (index_batch) {
            facts.index_ranges=std::move(index_batch.value);
            completed(facts.index_range_stage,index_batch.used);
            facts.index_range_stage.fallback=requested==Device::automatic&&index_batch.used==Device::cpu;
        } else facts.index_range_stage.message=index_batch.error;
        facts.fold_input=plan_lowir_folds(body);
        // The shared scalar input does not encode nowrap/exact/poison flags.
        // Keep such instructions as explicit skipped facts, rather than
        // interpreting stronger IR contracts as ordinary modular arithmetic.
        facts.fold_input.items.erase(std::remove_if(facts.fold_input.items.begin(),facts.fold_input.items.end(),
            [&](const LowirFoldItem& item) { return body.instructions[item.instruction].flags != 0; }),facts.fold_input.items.end());
        std::vector<bool> fold_candidate(body.instructions.size(),false);
        for(const auto& item:facts.fold_input.items) fold_candidate[item.instruction]=true;
        for(std::size_t i=0;i<body.instructions.size();++i)
            if(body.instructions[i].op==lowir::Opcode::Binary && !fold_candidate[i]) facts.skipped_folds.push_back(static_cast<lowir::InstId>(i));
        if(facts.fold_input.items.empty()) completed(facts.fold_stage,Device::cpu,false);
        else {
            facts.fold_stage.attempted=true;
            facts.fold=fold_lowir(facts.fold_input,requested);
            if(!facts.fold) { facts.fold_stage.state=FactState::error; facts.fold_stage.message=facts.fold.error; }
            else completed(facts.fold_stage,facts.fold.used);
        }
        if(!facts.skipped_folds.empty()) {
            result.complete=false;
            if(!facts.fold_stage.message.empty()) facts.fold_stage.message+="; ";
            facts.fold_stage.message+=std::to_string(facts.skipped_folds.size())+" binary instructions are outside independent supported literal folding";
        }
        type_columns(program,function,facts);
        if(!facts.type_error.empty()) { result.ok=false; result.complete=false; }
        if(facts.init_stage.state==FactState::empty) {
            completed(facts.reaching_definition_stage,Device::cpu,false);
        } else if(facts.init_stage.state==FactState::computed && !facts.init_partitions.partitions.empty()) {
            facts.reaching_definition_stage.attempted=true;
            bool success=true;
            for(const auto& partition:facts.init_partitions.partitions) {
                auto reached=reaching_definitions(partition,maximum_rounds);
                if(!reached) {
                    success=false;
                    facts.reaching_definition_stage.state=FactState::error;
                    facts.reaching_definition_stage.message=reached.error;
                    facts.reaching_definitions=LowirReachingDefinitions{};
                    break;
                }
                facts.reaching_definitions.rounds=std::max(facts.reaching_definitions.rounds,reached.value.rounds);
                for(auto& row:reached.value.loads) facts.reaching_definitions.loads.push_back(std::move(row));
            }
            if(success) {
                std::sort(facts.reaching_definitions.loads.begin(),facts.reaching_definitions.loads.end(),
                    [](const ReachingDefinitionUse& a,const ReachingDefinitionUse& b){
                        return a.instruction<b.instruction || (a.instruction==b.instruction && a.slot<b.slot);});
                completed(facts.reaching_definition_stage,Device::cpu);
            }
        } else facts.reaching_definition_stage.message="Direct local slot graph unavailable";
        if (facts.liveness_stage.state == FactState::computed) {
            facts.interval_stage.attempted = true;
            auto intervals = register_intervals(body, facts.liveness);
            if (intervals) {
                facts.intervals = std::move(intervals.value);
                completed(facts.interval_stage, Device::cpu);
            } else {
                facts.interval_stage.state = FactState::error;
                facts.interval_stage.message = intervals.error;
            }
        } else facts.interval_stage.message = "Liveness facts unavailable";

        if(facts.liveness_stage.state==FactState::computed && body.layout.size()==1) {
            const auto abi=target_model::describe(program.target).calling_convention;
            if(abi==target_model::CallingConvention::SysVAmd64||abi==target_model::CallingConvention::DarwinAmd64) {
                std::vector<LeafInstructionEffect> effects(body.instructions.size(),LeafInstructionEffect::unsupported);
                for(std::size_t i=0;i<body.instructions.size();++i){
                    const auto& inst=body.instructions[i];
                    const auto kind=inst.type.kind();
                    const bool integer=kind==lowir::TypeKind::I32||kind==lowir::TypeKind::U32||kind==lowir::TypeKind::I64;
                    if(!integer||inst.flags||inst.extra_count)continue;
                    if(inst.op==lowir::Opcode::Return && inst.ops[0].is(lowir::ValueKind::Temp))
                        effects[i]=LeafInstructionEffect::integer_return;
                    else if(inst.op==lowir::Opcode::Const||inst.op==lowir::Opcode::Copy)
                        effects[i]=LeafInstructionEffect::preserves_other_registers;
                    else if(inst.op==lowir::Opcode::Binary) {
                        const auto op=static_cast<lowir::BinaryOp>(inst.sub);
                        if(op==lowir::BinaryOp::Add||op==lowir::BinaryOp::Sub||op==lowir::BinaryOp::Mul||
                           op==lowir::BinaryOp::And||op==lowir::BinaryOp::Or||op==lowir::BinaryOp::Xor)
                            effects[i]=LeafInstructionEffect::preserves_other_registers;
                    }
                }
                facts.leaf_register_plan=assign_leaf_registers(body,facts.liveness,LeafIntegerAbi::sysv_x86_64,effects);
            }
        }
        facts.exception_flow = collect_native_exception_flow(body, facts.eh_regions,
            cfg ? &facts.cfg : nullptr,
            facts.init_partitions.partitions.size() == 1 ? &facts.init_input : nullptr,
            facts.stack_lifetime_stage.state == FactState::computed ? &facts.stack_lifetime : nullptr);
        facts.cleanup_exits=collect_cleanup_exit_paths(body,facts.exception_flow);
        finish_status(result,facts.cfg_stage); finish_status(result,facts.use_def_stage); finish_status(result,facts.fold_stage); finish_status(result,facts.dominance_stage); finish_status(result,facts.init_stage); finish_status(result,facts.liveness_stage); finish_status(result,facts.pointer_origin_stage); finish_status(result,facts.constprop_stage); finish_status(result,facts.loop_stage); finish_status(result,facts.phi_stage); finish_status(result,facts.postdominance_stage); finish_status(result,facts.control_dependence_stage); finish_status(result,facts.reaching_definition_stage); finish_status(result,facts.interval_stage); finish_status(result,facts.nullness_stage);
        result.functions.push_back(std::move(facts));
    }
    std::vector<LowirFunctionEffectInput> effect_inputs;
    for(const auto& function:result.functions) {
        LowirFunctionEffectInput input;
        input.symbol=function.symbol;
        const auto& symbol=program.symbols[function.symbol];
        input.available=symbol.detail<program.functions.size() && program.functions[symbol.detail].body;
        input.local=function.effect_summary; input.calls=function.local.calls;
        input.exceptions=function.local.exception_sites;
        effect_inputs.push_back(std::move(input));
    }
    result.interprocedural_effects=analyze_lowir_interprocedural_effects(program,result.call_graph,effect_inputs);
    result.call_effect_coverage=project_lowir_call_effect_coverage(result.interprocedural_effects);
    std::vector<LowirFunctionPointerOrigins> pointer_inputs;
    for(const auto& function:result.functions) pointer_inputs.push_back({function.symbol,function.pointer_origins});
    result.call_argument_origins=analyze_lowir_call_argument_origins(program,pointer_inputs);
    std::vector<LowirFunctionConstProp> constant_inputs;
    std::vector<LowirFunctionReturnPointerOrigins> return_inputs;
    std::vector<LowirLocalUnwindFacts> unwind_inputs;
    for(const auto& function:result.functions) {
        constant_inputs.push_back({function.symbol,function.constprop});
        return_inputs.push_back({function.symbol,function.return_origins});
        unwind_inputs.push_back({function.symbol,function.exception_flow,function.cleanup_exits});
    }
    result.direct_call_constants=analyze_lowir_direct_call_constants(program,constant_inputs);
    result.direct_return_aliases=project_lowir_direct_return_aliases(result.call_graph,result.call_argument_origins,return_inputs);
    result.unwind_calls=summarize_lowir_unwind_calls(result.call_graph,result.interprocedural_effects,{},unwind_inputs);
    return result;
}

bool write_lowir_facts_json(std::ostream& output,const LowirFacts& facts,const std::string& input_name) {
    output<<"{\"schema\":\"cxc.gpu-stage.v1\",\"stage\":\"lowir-facts\",\"factsSchema\":\"cxc.lowir-facts.v1\",\"ok\":"<<(facts.ok?"true":"false")
        <<",\"complete\":"<<(facts.complete?"true":"false")<<",\"optimizationChanged\":false,\"loweringDevice\":\"cpu\",\"requested\":";
    quote(output,device_name(facts.requested)); output<<",\"target\":"; quote(output,target_model::spelling(facts.target));
    output<<",\"input\":"; quote(output,input_name);
    output<<",\"callGraph\":{\"functions\":";numbers(output,facts.call_graph.functions);
    output<<",\"edges\":[";
    for(std::size_t i=0;i<facts.call_graph.edges.size();++i){
        if(i)output<<',';const auto& edge=facts.call_graph.edges[i];
        output<<"{\"caller\":"<<edge.caller<<",\"callee\":";id_or_null(output,edge.callee);
        output<<",\"instruction\":"<<edge.instruction<<",\"targetKind\":"<<unsigned(edge.target_kind)
              <<",\"recursive\":"<<(i<facts.call_graph.recursive_edges.size()&&facts.call_graph.recursive_edges[i]?"true":"false")<<'}';
    }
    output<<"],\"components\":[";
    for(std::size_t i=0;i<facts.call_graph.components.size();++i){
        if(i)output<<',';const auto& c=facts.call_graph.components[i];
        output<<"{\"recursive\":"<<(c.kind==LowirCallComponentKind::recursive?"true":"false")
              <<",\"functions\":";numbers(output,c.functions);output<<'}';
    }
    const auto& propagated=facts.interprocedural_effects;
    output<<"]},\"callArgumentOrigins\":{\"arguments\":[";
    for(std::size_t j=0;j<facts.call_argument_origins.arguments.size();++j) {
        if(j)output<<',';
        const auto& row=facts.call_argument_origins.arguments[j];
        output<<"{\"caller\":";id_or_null(output,row.caller);
        output<<",\"callee\":";id_or_null(output,row.callee);
        output<<",\"instruction\":"<<row.instruction<<",\"ordinal\":"<<row.ordinal
            <<",\"targetKind\":"<<unsigned(row.target_kind)<<",\"kind\":"<<unsigned(row.kind)
            <<",\"temporary\":";id_or_null(output,row.temp);
        output<<",\"unknown\":"<<(row.unknown?"true":"false")<<",\"line\":"<<row.location.line<<",\"column\":"<<row.location.column<<",\"origins\":[";
        for(std::size_t q=0;q<row.origins.size();++q) {
            if(q)output<<',';const auto& origin=row.origins[q];
            output<<"{\"kind\":"<<unsigned(origin.kind)<<",\"id\":";id_or_null(output,origin.id);output<<'}';
        }
        output<<"]}";
    }
    output<<"],\"issues\":[";
    for(std::size_t j=0;j<facts.call_argument_origins.issues.size();++j) {
        if(j)output<<',';
        const auto& row=facts.call_argument_origins.issues[j];
        output<<"{\"caller\":";id_or_null(output,row.caller);
        output<<",\"callee\":";id_or_null(output,row.callee);
        output<<",\"instruction\":"<<row.instruction<<",\"issue\":"<<unsigned(row.issue)<<'}';
    }
    output<<"]},\"callEffectCoverage\":[";
    for(std::size_t i=0;i<facts.call_effect_coverage.calls.size();++i) {
        if(i)output<<',';
        const auto& row=facts.call_effect_coverage.calls[i];
        output<<"{\"caller\":";id_or_null(output,row.coverage.caller);
        output<<",\"callee\":";id_or_null(output,row.coverage.callee);
        output<<",\"instruction\":"<<row.coverage.instruction
            <<",\"usesSummary\":"<<(row.uses_propagated_effects?"true":"false")
            <<",\"bodyCoverageComplete\":"<<(row.body_coverage_complete?"true":"false")
            <<",\"allBoundariesPresent\":"<<(row.all_nonlocal_boundaries_present?"true":"false")
            <<",\"mayRead\":"<<(row.may_read?"true":"false")
            <<",\"mayWrite\":"<<(row.may_write?"true":"false")
            <<",\"mayUnwind\":"<<(row.may_unwind?"true":"false")<<'}';
    }
    output<<"],\"directCallConstants\":[";
    for(std::size_t i=0;i<facts.direct_call_constants.arguments.size();++i) {
        if(i)output<<',';
        const auto& row=facts.direct_call_constants.arguments[i];
        output<<"{\"caller\":";id_or_null(output,row.caller);
        output<<",\"callee\":";id_or_null(output,row.callee);
        output<<",\"instruction\":"<<row.instruction<<",\"ordinal\":"<<row.ordinal
            <<",\"state\":"<<unsigned(row.fact.state)<<",\"temporary\":";
        id_or_null(output,row.temp);
        if(row.fact.value)output<<",\"value\":"<<*row.fact.value;
        output<<'}';
    }
    output<<"],\"directReturnAliases\":[";
    for(std::size_t i=0;i<facts.direct_return_aliases.size();++i) {
        if(i)output<<',';
        const auto& row=facts.direct_return_aliases[i];
        output<<"{\"caller\":";id_or_null(output,row.caller);
        output<<",\"callee\":";id_or_null(output,row.callee);
        output<<",\"instruction\":"<<row.instruction<<",\"evidence\":[";
        for(std::size_t j=0;j<row.evidence.size();++j) {
            if(j)output<<',';
            const auto& item=row.evidence[j];
            output<<"{\"kind\":"<<unsigned(item.kind)<<",\"id\":";
            id_or_null(output,item.id);
            output<<",\"returnInstruction\":";id_or_null(output,item.return_instruction);
            output<<",\"parameter\":";id_or_null(output,item.parameter);
            if(item.kind==DirectReturnAliasKind::caller_origin) {
                output<<",\"callerOrigin\":{\"kind\":"<<unsigned(item.caller_origin.kind)<<",\"id\":";
                id_or_null(output,item.caller_origin.id);output<<'}';
            }
            output<<'}';
        }
        output<<"]}";
    }
    output<<"],\"unwindCalls\":[";
    for(std::size_t i=0;i<facts.unwind_calls.calls.size();++i) {
        if(i)output<<',';
        const auto& row=facts.unwind_calls.calls[i];
        output<<"{\"caller\":";id_or_null(output,row.edge.caller);
        output<<",\"callee\":";id_or_null(output,row.edge.callee);
        output<<",\"instruction\":"<<row.edge.instruction<<",\"boundary\":"<<unsigned(row.boundary)
            <<",\"conflictingDeclarations\":"<<(row.conflicting_declarations?"true":"false")
            <<",\"effectCoverage\":"<<(row.has_effect_coverage?"true":"false")
            <<",\"localFacts\":"<<(row.has_local_facts?"true":"false")
            <<",\"localExitsTruncated\":"<<(row.local_exits_truncated?"true":"false")<<",\"cleanupExits\":[";
        bool first=true;
        for(const auto& handler:row.handlers)for(const auto& exit:handler.exits) {
            if(!first)output<<',';first=false;
            output<<"{\"origin\":";id_or_null(output,exit.origin);
            output<<",\"handler\":";id_or_null(output,exit.handler);
            output<<",\"exit\":";id_or_null(output,exit.exit);
            output<<",\"kind\":"<<unsigned(exit.kind)<<'}';
        }
        output<<"]}";
    }
    output<<"],\"interproceduralEffects\":{\"scope\":\"program-local-direct-definitions\","
        <<"\"identity\":\"lowir-symbol-id\",\"propagation\":\"scc-definition-closure\","
        <<"\"instructionScope\":\"all-laid-out-blocks\",\"executionDevice\":\"cpu\",\"optimizationChanged\":false,"
        <<"\"bodyCoverageComplete\":"<<(propagated.body_coverage_complete?"true":"false")
        <<",\"allNonlocalCallsHaveBoundary\":"<<(propagated.all_nonlocal_boundaries_present?"true":"false")
        <<",\"unavailableDefinitions\":";numbers(output,propagated.unavailable_definitions);
    output<<",\"functions\":[";
    for(std::size_t i=0;i<propagated.functions.size();++i) {
        if(i) output<<',';
        const auto& function=propagated.functions[i];
        output<<"{\"symbol\":"<<function.symbol<<",\"scc\":";
        if(function.component==static_cast<std::size_t>(-1)) output<<"null"; else output<<function.component;
        output<<",\"recursive\":"<<(function.recursive?"true":"false")
            <<",\"reachesRecursion\":"<<(function.reaches_recursion?"true":"false")
            <<",\"localSummaryAvailable\":"<<(function.local_summary_available?"true":"false")
            <<",\"bodyCoverageComplete\":"<<(function.body_coverage_complete?"true":"false")
            <<",\"allNonlocalCallsHaveBoundary\":"<<(function.all_nonlocal_boundaries_present?"true":"false")
            <<",\"reachableDefinitions\":";numbers(output,function.reachable_definitions);
        output<<",\"uncoveredCalls\":";numbers(output,function.uncovered_calls);
        output<<",\"localCounts\":";effect_counts_json(output,function.local);
        output<<",\"intrinsic\":";effect_domain_json(output,function.intrinsic);
        output<<",\"effects\":";effect_domain_json(output,function.propagated);output<<'}';
    }
    output<<"],\"calls\":[";
    for(std::size_t i=0;i<propagated.calls.size();++i) {
        if(i) output<<',';
        const auto& call=propagated.calls[i];
        output<<"{\"caller\":"<<call.caller<<",\"callee\":";id_or_null(output,call.callee);
        output<<",\"instruction\":"<<call.instruction<<",\"targetKind\":";quote(output,effect_call_kind(call.target_kind));
        output<<",\"boundaryPresent\":"<<(call.boundary_present?"true":"false")
            <<",\"usesLocalSummary\":"<<(call.uses_local_summary?"true":"false")
            <<",\"unavailableDefinition\":"<<(call.unavailable_definition?"true":"false")
            <<",\"mayReadNonlocalMemory\":"<<(call.may_read?"true":"false")
            <<",\"mayWriteNonlocalMemory\":"<<(call.may_write?"true":"false")
            <<",\"mayUnwind\":"<<(call.may_unwind?"true":"false")
            <<",\"declaredNoReturn\":"<<(call.declared_noreturn?"true":"false")
            <<",\"location\":{\"file\":";quote(output,call.source_file);
        output<<",\"line\":"<<call.location.line<<",\"column\":"<<call.location.column<<",\"columnUnit\":\"byte\"}}";
    }
    output<<"]},\"functions\":[";
    for(std::size_t n=0;n<facts.functions.size();++n) {
        if(n) output<<',';
        const auto& f=facts.functions[n];
        output<<"{\"symbol\":"<<f.symbol<<",\"name\":"; quote(output,f.name); output<<",\"objectName\":"; quote(output,f.object_name);
        output<<",\"signature\":"; id_or_null(output,f.signature);
        output<<",\"location\":{\"file\":"; quote(output,f.source_file); output<<",\"line\":"<<f.location.line<<",\"column\":"<<f.location.column<<"},\"cfg\":{";
        stage_fields(output,f.cfg_stage); output<<",\"entry\":"; id_or_null(output,f.cfg.entry);
        output<<",\"blockIds\":"; numbers(output,f.cfg.block_ids); output<<",\"predecessorOffsets\":"; numbers(output,f.cfg.predecessor_offsets);
        output<<",\"predecessors\":"; numbers(output,f.cfg.predecessors); output<<",\"reachable\":"; numbers(output,f.reachability.reachable);
        output<<",\"rounds\":"<<f.reachability.rounds<<"},\"unreachableSource\":[";
        for(std::size_t i=0;i<f.unreachable_source.size();++i) {
            if(i) output<<',';
            const auto& item=f.unreachable_source[i];
            output<<"{\"block\":"<<item.block<<",\"instruction\":"<<item.instruction
                  <<",\"fileId\":"<<item.location.file<<",\"line\":"<<item.location.line
                  <<",\"column\":"<<item.location.column<<",\"source\":";
            quote(output,item.source_file);
            output<<",\"columnUnit\":\"byte\",\"unreachable\":true}";
        }
        output<<"],\"dominators\":{";
        stage_fields(output,f.dominance_stage);
        output<<",\"rows\":[";
        for(std::size_t j=0;j<f.dominance.dominators.size();++j) {
            if(j) output<<',';
            numbers(output,f.dominance.dominators[j]);
        }
        output<<"],\"immediate\":[";
        for(std::size_t j=0;j<f.dominance.immediate_dominator.size();++j) {
            if(j) output<<',';
            id_or_null(output,f.dominance.immediate_dominator[j]);
        }
        output<<"]},\"loopPlanning\":{";
        stage_fields(output,f.loop_stage);
        output<<",\"loops\":[";
        for(std::size_t j=0;j<f.loops.loops.size();++j) {
            if(j)output<<',';
            const auto& loop=f.loops.loops[j];
            output<<"{\"header\":"<<loop.header<<",\"latches\":";numbers(output,loop.latches);
            output<<",\"members\":";numbers(output,loop.members);
            output<<",\"parent\":";id_or_null(output,loop.parent);
            output<<",\"children\":";numbers(output,loop.children);
            output<<",\"exits\":[";
            for(std::size_t k=0;k<loop.exits.size();++k) {
                if(k)output<<',';
                output<<"{\"from\":"<<loop.exits[k].from<<",\"to\":"<<loop.exits[k].to<<'}';
            }
            output<<"]}";
        }
        output<<"],\"irreducible\":[";
        for(std::size_t j=0;j<f.loops.irreducible_regions.size();++j) {
            if(j)output<<',';
            const auto& region=f.loops.irreducible_regions[j];
            output<<"{\"members\":";numbers(output,region.members);
            output<<",\"entries\":";numbers(output,region.entries);output<<'}';
        }
        output<<"]},\"phiTransfers\":{";
        stage_fields(output,f.phi_stage);
        output<<",\"edges\":[";
        for(std::size_t j=0;j<f.phi_edges.edges.size();++j) {
            if(j)output<<',';
            const auto& edge=f.phi_edges.edges[j];
            output<<"{\"predecessor\":"<<edge.predecessor<<",\"successor\":"<<edge.successor
                  <<",\"critical\":"<<(edge.critical?"true":"false")<<",\"transfers\":[";
            for(std::size_t k=0;k<edge.transfers.size();++k) {
                if(k)output<<',';
                const auto& transfer=edge.transfers[k];
                output<<"{\"destination\":"<<transfer.destination<<",\"sourceKind\":"
                      <<static_cast<unsigned>(transfer.source.kind)<<",\"sourceIndex\":"<<transfer.source.index<<'}';
            }
            output<<"]}";
        }
        output<<"]},\"postdominance\":{";
        stage_fields(output,f.postdominance_stage);
        output<<",\"virtualExit\":"<<f.postdominance.virtual_exit<<",\"blocks\":[";
        for (std::size_t j=0; j<f.postdominance.status.size(); ++j) {
            if(j)output<<',';
            output<<"{\"dense\":"<<j<<",\"block\":"<<f.cfg.block_ids[j]
                  <<",\"status\":"<<static_cast<unsigned>(f.postdominance.status[j])
                  <<",\"immediate\":"<<f.postdominance.immediate_post_dominator[j]<<",\"postdominators\":";
            numbers(output,f.postdominance.post_dominators[j]); output<<'}';
        }
        output<<"]},\"controlDependence\":{";
        stage_fields(output,f.control_dependence_stage);
        output<<",\"edges\":[";
        for(std::size_t j=0;j<f.control_dependence.edges.size();++j){
            if(j)output<<',';
            const auto& e=f.control_dependence.edges[j];
            output<<"{\"controller\":"<<e.controller<<",\"successor\":"<<e.successor
                  <<",\"dependent\":"<<e.dependent<<'}';
        }
        output<<"]},\"liveness\":{";
        stage_fields(output,f.liveness_stage);
        output<<",\"rounds\":"<<f.liveness.rounds<<",\"blocks\":[";
        for (std::size_t j=0; j<f.liveness.block_ids.size(); ++j) {
            if (j) output<<',';
            output<<"{\"block\":"<<f.liveness.block_ids[j]<<",\"liveIn\":";
            numbers(output,f.liveness.live_in[j]);
            output<<",\"liveOut\":"; numbers(output,f.liveness.live_out[j]); output<<'}';
        }
        output<<"]},\"reachingDefinitions\":{";
        stage_fields(output,f.reaching_definition_stage);
        output<<",\"rounds\":"<<f.reaching_definitions.rounds<<",\"loads\":[";
        for(std::size_t j=0;j<f.reaching_definitions.loads.size();++j) {
            if(j) output<<',';
            const auto& load=f.reaching_definitions.loads[j];
            output<<"{\"slot\":"<<load.slot<<",\"instruction\":"<<load.instruction<<",\"definitions\":";
            numbers(output,load.definitions);output<<'}';
        }
        output<<"]},\"registerIntervals\":{";
        stage_fields(output,f.interval_stage);
        output<<",\"values\":[";
        for(std::size_t j=0;j<f.intervals.intervals.size();++j){
            if(j)output<<',';
            const auto& v=f.intervals.intervals[j];
            output<<"{\"temporary\":"<<v.value<<",\"class\":"<<static_cast<unsigned>(v.type)
                  <<",\"first\":"<<v.first<<",\"last\":"<<v.last<<",\"crossesBlock\":"
                  <<(v.crosses_block?"true":"false")<<",\"parameter\":"<<(v.parameter?"true":"false")<<'}';
        }
        output<<"]},\"constantPropagation\":{";
        stage_fields(output,f.constprop_stage);
        output<<",\"rounds\":"<<f.constprop.rounds<<",\"foldBatches\":"<<f.constprop.fold_batches
              <<",\"converged\":"<<(f.constprop.converged?"true":"false")<<",\"temps\":[";
        for(std::size_t j=0;j<f.constprop.temps.size();++j) {
            if(j) output<<',';
            const auto& fact=f.constprop.temps[j];
            const char* name=fact.state==ConstState::known?"known":fact.state==ConstState::unsupported?"unsupported":
                fact.state==ConstState::invalid?"invalid":fact.state==ConstState::overflow?"overflow":"unknown";
            output<<"{\"temp\":"<<j<<",\"state\":"; quote(output,name);
            output<<",\"value\":"; if(fact.value) output<<*fact.value; else output<<"null";
            output<<'}';
        }
        output<<"]},\"pointerNullness\":{";
        stage_fields(output,f.nullness_stage);
        output<<",\"rounds\":"<<f.nullness.rounds<<",\"rows\":[";
        for(std::size_t j=0;j<f.nullness.rows.size();++j){
            if(j)output<<',';
            const auto& r=f.nullness.rows[j];
            output<<"{\"temporary\":"<<r.temp<<",\"state\":"<<static_cast<unsigned>(r.state)<<'}';
        }
        output<<"],\"dereferences\":[";
        for(std::size_t j=0;j<f.nullness.dereferences.size();++j){
            if(j)output<<',';
            const auto& r=f.nullness.dereferences[j];
            output<<"{\"instruction\":"<<r.instruction<<",\"temporary\":"<<r.address_temp
                  <<",\"state\":"<<static_cast<unsigned>(r.state)<<",\"line\":"<<r.location.line
                  <<",\"column\":"<<r.location.column<<'}';
        }
        output<<"]},\"localMemoryRanges\":[";
        for(std::size_t j=0;j<f.memory_ranges.size();++j){
            if(j)output<<',';
            const auto& r=f.memory_ranges[j];
            output<<"{\"instruction\":"<<r.instruction<<",\"temporary\":"<<r.address_temp
                  <<",\"access\":"<<static_cast<unsigned>(r.access)<<",\"status\":"<<static_cast<unsigned>(r.status)
                  <<",\"slot\":"<<r.slot_id<<",\"offset\":"<<r.byte_offset
                  <<",\"width\":"<<r.access_width_bytes<<",\"slotBytes\":"<<r.slot_size_bytes<<'}';
        }
        output<<"],\"instructionLocations\":[";
        for(std::size_t j=0;j<f.instruction_sources.size();++j) {
            if(j)output<<',';
            const auto& row=f.instruction_sources[j];
            output<<"{\"instruction\":"<<row.instruction<<",\"source\":";quote(output,row.source_file);
            output<<",\"line\":"<<row.location.line<<",\"column\":"<<row.location.column<<",\"columnUnit\":\"byte\"}";
        }
        output<<"],\"adjacentSlotOverlaps\":{\"skipped\":"<<f.slot_overlaps.skipped<<",\"truncated\":"<<(f.slot_overlaps.truncated?"true":"false")<<",\"pairs\":[";
        for(std::size_t j=0;j<f.slot_overlaps.pairs.size();++j) {
            if(j)output<<',';
            const auto& p=f.slot_overlaps.pairs[j];
            output<<"{\"slot\":"<<p.slot_id<<",\"first\":"<<p.first<<",\"second\":"<<p.second<<",\"relation\":"<<unsigned(p.relation)<<'}';
        }
        output<<"]},\"localStoreLiveness\":{\"scope\":\"direct-local-within-block\",\"stores\":[";
        for(std::size_t j=0;j<f.local_store_liveness.stores.size();++j) {
            if(j)output<<',';
            const auto& store=f.local_store_liveness.stores[j];
            output<<"{\"instruction\":";id_or_null(output,store.store);
            output<<",\"overwrittenBy\":";id_or_null(output,store.overwritten_by);
            output<<'}';
        }
        output<<"],\"unsupported\":";numbers(output,f.local_store_liveness.unsupported);
        output<<"},\"localAliasPairs\":{\"truncated\":"<<(f.alias_pairs.truncated?"true":"false")<<",\"rows\":[";
        for(std::size_t j=0;j<f.alias_pairs.rows.size();++j){if(j)output<<',';const auto& r=f.alias_pairs.rows[j];
            output<<"{\"first\":"<<r.first<<",\"second\":"<<r.second<<",\"relation\":"<<unsigned(r.relation)<<'}';}
        output<<"]},\"returnPointerOrigins\":[";
        for(std::size_t j=0;j<f.return_origins.size();++j) {
            if(j)output<<',';
            const auto& r=f.return_origins[j];
            output<<"{\"instruction\":"<<r.instruction<<",\"block\":"<<r.block<<",\"temporary\":"<<r.value_temp
                <<",\"line\":"<<r.location.line<<",\"column\":"<<r.location.column<<",\"evidence\":[";
            for(std::size_t q=0;q<r.evidence.size();++q) {
                if(q)output<<',';const auto& e=r.evidence[q];
                output<<"{\"kind\":"<<unsigned(e.kind)<<",\"id\":";id_or_null(output,e.id);output<<'}';
            }
            output<<"]}";
        }
        output<<"],\"stackAddressStores\":[";
        for(std::size_t j=0;j<f.stack_address_stores.size();++j) {
            if(j)output<<',';
            const auto& row=f.stack_address_stores[j];
            output<<"{\"instruction\":"<<row.instruction<<",\"slot\":"<<row.slot
                <<",\"valueTemp\":";id_or_null(output,row.value_temp);
            output<<",\"addressTemp\":";id_or_null(output,row.address_temp);
            output<<",\"destination\":"<<unsigned(row.destination)<<",\"symbol\":";
            id_or_null(output,row.symbol);
            output<<",\"definiteSlotOrigin\":"<<(row.definite_slot_origin?"true":"false")
                <<",\"line\":"<<row.location.line<<",\"column\":"<<row.location.column<<'}';
        }
        output<<"],\"branchIndexBounds\":[";
        for(std::size_t j=0;j<f.branch_index_bounds.size();++j) {
            if(j)output<<',';
            const auto& row=f.branch_index_bounds[j];
            output<<"{\"instruction\":"<<row.index.instruction<<",\"slot\":"<<row.index.slot
                <<",\"branch\":"<<row.branch<<",\"comparison\":"<<row.comparison
                <<",\"destination\":"<<row.destination<<",\"temporary\":"<<row.subject
                <<",\"trueEdge\":"<<(row.true_edge?"true":"false")
                <<",\"contradictory\":"<<(row.contradictory?"true":"false")
                <<",\"minimumOffset\":"<<row.index.minimum_offset
                <<",\"maximumOffset\":"<<row.index.maximum_offset
                <<",\"slotBytes\":"<<row.index.slot_bytes<<",\"status\":"<<unsigned(row.index.status)<<'}';
        }
        output<<"],\"phiEdgeRanges\":[";
        for(std::size_t j=0;j<f.phi_edge_ranges.size();++j) {
            if(j)output<<',';
            const auto& row=f.phi_edge_ranges[j];
            output<<"{\"phi\":"<<row.incoming.phi<<",\"predecessor\":"<<row.incoming.predecessor
                <<",\"destination\":"<<row.incoming.destination<<",\"temporary\":"<<row.incoming.temporary
                <<",\"sourceTemp\":";id_or_null(output,row.incoming.source);
            output<<",\"branch\":";id_or_null(output,row.branch);
            output<<",\"trueEdge\":"<<(row.true_edge?"true":"false")
                <<",\"signedState\":"<<unsigned(row.signed_range.state)
                <<",\"unsignedState\":"<<unsigned(row.unsigned_range.state);
            if(row.signed_range.interval.known)
                output<<",\"minimumSigned\":"<<row.signed_range.interval.minimum
                    <<",\"maximumSigned\":"<<row.signed_range.interval.maximum;
            if(row.unsigned_range.interval.known)
                output<<",\"minimumUnsigned\":"<<row.unsigned_range.interval.minimum
                    <<",\"maximumUnsigned\":"<<row.unsigned_range.interval.maximum;
            output<<'}';
        }
        output<<"],\"phiIncomingConstants\":[";
        for(std::size_t j=0;j<f.phi_constants.observations.size();++j) {
            if(j)output<<',';
            const auto& row=f.phi_constants.observations[j];
            output<<"{\"predecessor\":"<<row.predecessor<<",\"successor\":"<<row.successor
                <<",\"destination\":"<<row.destination<<",\"status\":"<<unsigned(row.status)
                <<",\"sourceTemp\":";id_or_null(output,row.source_temporary);
            if(row.value)output<<",\"value\":"<<*row.value;
            output<<'}';
        }
        output<<"],\"copyLifetimeEffects\":[";
        auto copy_range=[&](const LowirCopyLocalRange& range) {
            output<<"{\"slot\":";id_or_null(output,range.slot);
            if(range.offset)output<<",\"offset\":"<<*range.offset;
            if(range.bytes)output<<",\"bytes\":"<<*range.bytes;
            output<<'}';
        };
        for(std::size_t j=0;j<f.copy_lifetime_effects.size();++j) {
            if(j)output<<',';
            const auto& row=f.copy_lifetime_effects[j];
            output<<"{\"instruction\":"<<row.instruction<<",\"zeroInit\":"<<(row.zero_init?"true":"false")
                <<",\"sourceRange\":";copy_range(row.source_range);
            output<<",\"destinationRange\":";copy_range(row.destination_range);
            if(row.origin_match.same_slot)output<<",\"sameSlot\":"<<(*row.origin_match.same_slot?"true":"false");
            if(row.origin_match.same_range)output<<",\"sameRange\":"<<(*row.origin_match.same_range?"true":"false");
            if(row.initialization)output<<",\"completeSlotInitialization\":"<<(row.initialization->complete_slot?"true":"false");
            output<<",\"line\":"<<row.location.line<<",\"column\":"<<row.location.column<<'}';
        }
        output<<"],\"memoryTransferOverlap\":[";
        for(std::size_t j=0;j<f.transfer_overlaps.size();++j) {
            if(j)output<<',';
            const auto& r=f.transfer_overlaps[j];
            output<<"{\"instruction\":"<<r.instruction<<",\"relation\":"<<unsigned(r.overlap.relation)
                <<",\"sameSlot\":"<<(r.overlap.same_slot?"true":"false")<<",\"policy\":"<<unsigned(r.policy)
                <<",\"sourceSlot\":";id_or_null(output,r.source.slot);
            output<<",\"destinationSlot\":";id_or_null(output,r.destination.slot);
            if(r.source.offset)output<<",\"sourceOffset\":"<<*r.source.offset;
            if(r.destination.offset)output<<",\"destinationOffset\":"<<*r.destination.offset;
            if(r.source.bytes)output<<",\"sourceBytes\":"<<*r.source.bytes;
            if(r.destination.bytes)output<<",\"destinationBytes\":"<<*r.destination.bytes;
            output<<'}';
        }
        output<<"],\"releaseAcquireCandidates\":{\"advisory\":true,\"truncated\":"<<(f.release_acquire.truncated?"true":"false")<<",\"pairs\":[";
        for(std::size_t j=0;j<f.release_acquire.potential_pairs.size();++j) {
            if(j)output<<',';
            const auto& r=f.release_acquire.potential_pairs[j];
            output<<"{\"release\":"<<r.release.instruction<<",\"acquire\":"<<r.acquire.instruction
                <<",\"storageKind\":"<<unsigned(r.storage.kind)<<",\"storageId\":";id_or_null(output,r.storage.id);output<<'}';
        }
        output<<"],\"unknownOrigins\":[";
        for(std::size_t j=0;j<f.release_acquire.unknown_origins.size();++j) {
            if(j)output<<',';
            const auto& r=f.release_acquire.unknown_origins[j];
            output<<"{\"instruction\":"<<r.instruction<<",\"temporary\":";id_or_null(output,r.pointer);output<<'}';
        }
        output<<"]},\"mixedAtomicAccesses\":{\"advisory\":true,\"truncated\":"
              <<(f.mixed_atomic.truncated?"true":"false")<<",\"comparisons\":"<<f.mixed_atomic.comparisons<<",\"pairs\":[";
        for(std::size_t j=0;j<f.mixed_atomic.potential_pairs.size();++j) {
            if(j)output<<',';
            const auto& row=f.mixed_atomic.potential_pairs[j];
            output<<"{\"atomicInstruction\":"<<row.atomic.instruction<<",\"plainInstruction\":"<<row.plain_instruction
                <<",\"atomicOpcode\":"<<unsigned(row.atomic.opcode)<<",\"atomicOrder\":"<<unsigned(row.atomic.order)
                <<",\"atomicEffect\":"<<unsigned(row.atomic.effect)<<",\"plainAccess\":"<<unsigned(row.plain_access)
                <<",\"storageKind\":"<<unsigned(row.storage.kind)<<",\"storageId\":";
            id_or_null(output,row.storage.id); output<<'}';
        }
        auto unknown_accesses=[&](const auto& rows) {
            for(std::size_t j=0;j<rows.size();++j) {
                if(j)output<<',';
                output<<"{\"instruction\":"<<rows[j].instruction<<",\"temporary\":";
                id_or_null(output,rows[j].pointer); output<<'}';
            }
        };
        output<<"],\"unknownAtomicOrigins\":["; unknown_accesses(f.mixed_atomic.unknown_atomic_origins);
        output<<"],\"unknownPlainOrigins\":["; unknown_accesses(f.mixed_atomic.unknown_plain_origins);
        output<<"]},\"atomicOrders\":[";
        for(std::size_t j=0;j<f.atomics.size();++j){if(j)output<<',';const auto& r=f.atomics[j];
            output<<"{\"instruction\":"<<r.instruction<<",\"opcode\":"<<unsigned(r.opcode)<<",\"order\":"<<unsigned(r.order)<<",\"effect\":"<<unsigned(r.effect)<<'}';}
        output<<"],\"exceptionRegions\":[";
        for(std::size_t j=0;j<f.eh_regions.markers.size();++j){if(j)output<<',';const auto& r=f.eh_regions.markers[j];
            output<<"{\"instruction\":"<<r.instruction<<",\"block\":"<<r.block<<",\"kind\":"<<unsigned(r.kind)<<",\"line\":"<<r.source.line<<",\"column\":"<<r.source.column<<'}';}
        output<<"],\"nativeExceptionFlow\":{\"kind\":\"declared-handler-may-reach\",\"paths\":[";
        for(std::size_t j=0;j<f.exception_flow.paths.size();++j) {
            if(j) output<<',';
            const auto& path=f.exception_flow.paths[j];
            output<<"{\"originMarker\":"<<path.edge.origin<<",\"from\":"<<path.edge.from
                  <<",\"handlerBlock\":"<<path.edge.to<<",\"handlerMarker\":"<<path.edge.handler_marker
                  <<",\"reachableBlocks\":"; numbers(output,path.reachable_blocks);
            output<<",\"initSites\":[";
            for(std::size_t k=0;k<path.init_sites.size();++k) {
                if(k) output<<',';
                const auto& site=path.init_sites[k];
                output<<"{\"node\":"<<site.node<<",\"instruction\":"<<site.instruction
                      <<",\"block\":"<<site.block<<",\"line\":"<<site.location.line
                      <<",\"column\":"<<site.location.column<<'}';
            }
            output<<"],\"stackObservations\":[";
            for(std::size_t k=0;k<path.stack_observations.size();++k) {
                if(k) output<<',';
                const auto& observation=path.stack_observations[k];
                output<<"{\"instruction\":"<<observation.instruction<<",\"block\":"<<observation.block
                      <<",\"allocation\":"<<observation.allocation<<",\"restore\":"<<observation.restore<<'}';
            }
            output<<"],\"stackUnsupported\":"<<path.stack_unsupported.size()<<'}';
        }
        output<<"],\"issues\":[";
        for(std::size_t j=0;j<f.exception_flow.issues.size();++j) {
            if(j) output<<',';
            const auto& issue=f.exception_flow.issues[j];
            output<<"{\"kind\":"<<unsigned(issue.kind)<<",\"instruction\":"; id_or_null(output,issue.instruction);
            output<<",\"block\":"; id_or_null(output,issue.block); output<<'}';
        }
        const auto lifetime_policy=evaluate_native_strict_lifetime_policy(f);
        output<<"]},\"nativeStrictLifetime\":{\"scope\":\"local-stack-epoch\",\"status\":";
        switch(lifetime_policy.status) {
        case StrictLifetimeStatus::safe_verified: quote(output,"covered-no-findings"); break;
        case StrictLifetimeStatus::proven_violation: quote(output,"proven-violation"); break;
        case StrictLifetimeStatus::advisory_only: quote(output,"advisory-only"); break;
        case StrictLifetimeStatus::unsupported: quote(output,"unsupported"); break;
        }
        output<<",\"provenViolationCount\":"<<lifetime_policy.proven_violation_count
              <<",\"advisoryCount\":"<<lifetime_policy.advisory_count
              <<",\"unsupportedCount\":"<<lifetime_policy.unsupported_count<<",\"findings\":[";
        for(std::size_t j=0;j<lifetime_policy.findings.size();++j) {
            if(j) output<<',';
            const auto& finding=lifetime_policy.findings[j];
            output<<"{\"kind\":"; quote(output,finding.kind==StrictLifetimeFindingKind::proven_violation
                ?"proven-violation":finding.kind==StrictLifetimeFindingKind::advisory?"advisory":"unsupported");
            output<<",\"code\":"; quote(output,finding.rule_code);
            output<<",\"source\":"; quote(output,finding.source_file);
            output<<",\"line\":"<<finding.location.line<<",\"column\":"<<finding.location.column
                  <<",\"columnUnit\":\"byte\",\"detail\":"; quote(output,finding.detail);
            output<<",\"instruction\":"; id_or_null(output,finding.instruction);
            output<<",\"allocation\":"; id_or_null(output,finding.allocation);
            output<<",\"restore\":"; id_or_null(output,finding.restore); output<<'}';
        }
        output<<"]},\"inductionPatterns\":[";
        for(std::size_t j=0;j<f.induction.size();++j){if(j)output<<',';const auto& r=f.induction[j];
            output<<"{\"header\":"<<r.header<<",\"latch\":"<<r.latch<<",\"temporary\":"<<r.induction
                <<",\"update\":"<<r.update<<",\"initialKind\":"<<unsigned(r.initial.kind)<<",\"initialIndex\":"<<r.initial.index<<",\"stride\":"<<r.stride<<'}';}
        output<<"],\"affineLoopBounds\":[";
        for(std::size_t j=0;j<f.affine_loop_bounds.size();++j) {
            if(j)output<<',';
            const auto& row=f.affine_loop_bounds[j];
            output<<"{\"header\":"<<row.header<<",\"latch\":"<<row.latch<<",\"exit\":"<<row.exit
                <<",\"temporary\":"<<row.induction<<",\"comparison\":"<<row.comparison
                <<",\"stride\":"<<row.stride<<",\"width\":"<<row.width<<",\"initial\":"<<row.initial<<",\"bound\":"<<row.bound;
            if(row.trip_count)output<<",\"continuingHeaderVisits\":"<<row.trip_count->continuing_headers<<",\"terminalValue\":"<<row.trip_count->terminal_value;
            else output<<",\"continuingHeaderVisits\":null";
            output<<'}';
        }
        output<<"],\"valueIntervals\":[";
        bool interval_first=true;
        for(std::size_t j=0;j<f.value_intervals.temps.size();++j){
            const auto& r=f.value_intervals.temps[j];if(!r.known)continue;
            if(!interval_first)output<<',';interval_first=false;
            output<<"{\"temporary\":"<<j<<",\"width\":"<<r.width<<",\"minimumUnsigned\":"<<r.minimum<<",\"maximumUnsigned\":"<<r.maximum<<'}';
        }
        output<<"],\"knownBits\":{\"converged\":"<<(f.known_bits.converged?"true":"false")<<",\"rounds\":"<<f.known_bits.rounds<<",\"rows\":[";
        bool first_bits=true;
        for(std::size_t j=0;j<f.known_bits.temps.size();++j) {
            const auto& r=f.known_bits.temps[j];
            if(!r.width || !(r.known_zero || r.known_one)) continue;
            if(!first_bits)output<<',';first_bits=false;
            output<<"{\"temporary\":"<<j<<",\"width\":"<<r.width<<",\"knownZero\":"<<r.known_zero<<",\"knownOne\":"<<r.known_one<<'}';
        }
        output<<"]},\"unsignedBranchRanges\":[";
        for(std::size_t j=0;j<f.unsigned_branch_ranges.size();++j) {
            if(j) output<<',';
            const auto& r=f.unsigned_branch_ranges[j];
            output<<"{\"branch\":"<<r.branch<<",\"comparison\":"<<r.comparison<<",\"destination\":"<<r.destination
                <<",\"temporary\":"<<r.subject<<",\"trueEdge\":"<<(r.true_edge?"true":"false")
                <<",\"relation\":"<<unsigned(r.relation)<<",\"literal\":"<<r.literal<<",\"state\":"<<unsigned(r.result.state);
            if(r.result.interval.known)output<<",\"minimumUnsigned\":"<<r.result.interval.minimum<<",\"maximumUnsigned\":"<<r.result.interval.maximum;
            output<<'}';
        }
        output<<"],\"signedRanges\":[";
        bool first_signed=true;
        for(std::size_t j=0;j<f.signed_ranges.temps.size();++j){
            if(!f.signed_ranges.temps[j].known)continue;
            if(!first_signed)output<<',';first_signed=false;
            const auto& row=f.signed_ranges.temps[j];
            output<<"{\"temporary\":"<<j<<",\"width\":"<<row.width<<",\"minimum\":"<<row.minimum<<",\"maximum\":"<<row.maximum<<'}';
        }
        output<<"],\"signedBranchRanges\":[";
        for(std::size_t j=0;j<f.signed_branch_ranges.size();++j) {
            if(j)output<<',';
            const auto& row=f.signed_branch_ranges[j];
            output<<"{\"branch\":"<<row.branch<<",\"comparison\":"<<row.comparison
                <<",\"destination\":"<<row.destination<<",\"temporary\":"<<row.subject
                <<",\"trueEdge\":"<<(row.true_edge?"true":"false")<<",\"state\":"<<unsigned(row.result.state);
            if(row.result.interval.known)output<<",\"minimum\":"<<row.result.interval.minimum<<",\"maximum\":"<<row.result.interval.maximum;
            output<<'}';
        }
        output<<"],\"nullBranchEdges\":[";
        for(std::size_t j=0;j<f.null_branch_edges.size();++j) {
            if(j)output<<',';
            const auto& row=f.null_branch_edges[j];
            output<<"{\"branch\":"<<row.branch<<",\"comparison\":"<<row.compare<<",\"sourceBlock\":"<<row.source
                <<",\"destination\":"<<row.destination<<",\"temporary\":"<<row.pointer
                <<",\"trueEdge\":"<<(row.true_edge?"true":"false")<<",\"state\":"<<unsigned(row.state)<<'}';
        }
        output<<"],\"signedRangeBatch\":{\"cpuBatches\":"<<f.signed_ranges.cpu_batches
            <<",\"gpuBatches\":"<<f.signed_ranges.gpu_batches
            <<",\"converged\":"<<(f.signed_ranges.converged?"true":"false")<<",\"error\":";
        quote(output,f.signed_ranges.device_error);output<<"},\"indexRangeBatch\":{";
        stage_fields(output,f.index_range_stage);output<<",\"advisory\":true},\"indexRanges\":[";
        for(std::size_t j=0;j<f.index_ranges.size();++j){
            if(j)output<<',';const auto& row=f.index_ranges[j];
            output<<"{\"instruction\":"<<row.instruction<<",\"slot\":";id_or_null(output,row.slot);
            output<<",\"status\":"<<unsigned(row.status)<<",\"minimumOffset\":"<<row.minimum_offset
                <<",\"maximumOffset\":"<<row.maximum_offset<<",\"slotBytes\":"<<row.slot_bytes
                <<",\"line\":"<<row.location.line<<",\"column\":"<<row.location.column<<",\"columnUnit\":\"byte\",\"source\":";
            quote(output,row.source_file);output<<'}';
        }
        output<<"],\"integerFaults\":{\"status\":";
        quote(output,f.integer_faults_computed?"computed":"unavailable");
        output<<",\"advisory\":true,\"execution\":\"cpu\",\"reachability\":\"unknown\",\"records\":[";
        for(std::size_t j=0;j<f.integer_faults.size();++j) {
            if(j) output<<',';
            const auto& row=f.integer_faults[j];
            const char* kind=row.kind==IntegerFaultKind::divide_by_zero?"divide-by-zero":
                row.kind==IntegerFaultKind::signed_divide_overflow?"signed-divide-overflow":"shift-count-outside-width";
            const auto operand=[&](const IntegerOperandEvidence& evidence) {
                output<<"{\"kind\":";
                quote(output,evidence.kind==IntegerEvidenceKind::literal?"literal":
                    evidence.kind==IntegerEvidenceKind::constant_fact?"constant-fact":"unknown");
                output<<",\"bits\":";
                if(evidence.kind==IntegerEvidenceKind::unknown) output<<"null"; else output<<evidence.bits;
                output<<'}';
            };
            output<<"{\"kind\":";quote(output,kind);
            output<<",\"instruction\":"<<row.instruction<<",\"block\":"<<row.block<<",\"width\":"<<unsigned(row.width)
                <<",\"lhs\":";operand(row.lhs);output<<",\"rhs\":";operand(row.rhs);
            output<<",\"line\":"<<row.location.line<<",\"column\":"<<row.location.column<<",\"columnUnit\":\"byte\",\"source\":";
            quote(output,row.source_file);output<<'}';
        }
        output<<"]},\"leafRegisterPlan\":{\"status\":"<<unsigned(f.leaf_register_plan.status)<<",\"reason\":";
        quote(output,f.leaf_register_plan.reason?f.leaf_register_plan.reason:"");
        output<<",\"assignments\":[";
        for(std::size_t j=0;j<f.leaf_register_plan.assignments.size();++j){
            if(j)output<<',';const auto& row=f.leaf_register_plan.assignments[j];
            output<<"{\"temporary\":"<<row.value<<",\"register\":"<<unsigned(row.reg)<<'}';
        }
        output<<"]},\"memoryCopies\":[";

        for(std::size_t j=0;j<f.memory_copies.size();++j){
            if(j)output<<',';const auto& r=f.memory_copies[j];
            output<<"{\"instruction\":"<<r.instruction<<",\"zeroInit\":"<<(r.zero_init?"true":"false")
                <<",\"extentKnown\":"<<(r.extent_known?"true":"false")<<",\"bytes\":"<<r.bytes
                <<",\"sourceKind\":"<<unsigned(r.source.kind)<<",\"sourceIndex\":"<<r.source.index
                <<",\"destinationKind\":"<<unsigned(r.destination.kind)<<",\"destinationIndex\":"<<r.destination.index
                <<",\"overlap\":"<<unsigned(r.overlap)<<'}';
        }
        output<<"],\"memoryInitialization\":[";
        for(std::size_t j=0;j<f.memory_initialization.size();++j){
            if(j)output<<',';const auto& row=f.memory_initialization[j];
            output<<"{\"instruction\":"<<row.instruction<<",\"slot\":"<<row.slot
                <<",\"offset\":"<<row.byte_offset<<",\"size\":"<<row.bytes
                <<",\"zeroInit\":"<<(row.zero_init?"true":"false")
                <<",\"sourceKnown\":"<<(row.source_known?"true":"false")
                <<",\"completeSlot\":"<<(row.complete_slot?"true":"false")
                <<",\"line\":"<<row.location.line<<",\"column\":"<<row.location.column
                <<",\"columnUnit\":\"byte\",\"source\":";quote(output,row.source_file);output<<'}';
        }
        output<<"],\"stackLifetime\":{";stage_fields(output,f.stack_lifetime_stage);
        output<<",\"advisory\":true,\"rounds\":"<<f.stack_lifetime.rounds<<",\"observations\":[";
        for(std::size_t j=0;j<f.stack_lifetime.observations.size();++j){
            if(j)output<<',';const auto& row=f.stack_lifetime.observations[j];
            output<<"{\"instruction\":"<<row.instruction<<",\"temporary\":"<<row.address_temp
                <<",\"allocation\":"<<row.allocation<<",\"restore\":"<<row.restore
                <<",\"block\":"<<row.block<<",\"line\":"<<row.location.line<<",\"column\":"<<row.location.column
                <<",\"columnUnit\":\"byte\",\"source\":";quote(output,row.source_file);output<<'}';
        }
        output<<"],\"unsupported\":"<<f.stack_lifetime.unsupported.size()<<"},\"liveAliases\":{";
        stage_fields(output,f.live_borrow_stage);output<<",\"advisory\":true,\"rows\":[";
        for(std::size_t j=0;j<f.live_borrows.rows.size();++j){
            if(j)output<<',';const auto& row=f.live_borrows.rows[j];
            output<<"{\"instruction\":"<<row.instruction<<",\"temporary\":"<<row.temporary
                <<",\"slot\":"<<row.slot<<",\"reason\":"<<unsigned(row.reason)
                <<",\"line\":"<<row.location.line<<",\"column\":"<<row.location.column
                <<",\"columnUnit\":\"byte\",\"source\":";quote(output,row.source_file);output<<'}';
        }
        output<<"]},\"feasibleCfg\":{";stage_fields(output,f.feasible_cfg_stage);
        output<<",\"blockIds\":";numbers(output,f.feasible_cfg.cfg.block_ids);
        output<<",\"reachable\":";numbers(output,f.feasible_cfg.reachability.reachable);
        output<<",\"edges\":[";
        for(std::size_t j=0;j<f.feasible_cfg.edges.size();++j){
            if(j)output<<',';const auto& edge=f.feasible_cfg.edges[j];
            output<<"{\"from\":"<<edge.from<<",\"to\":"<<edge.to<<",\"instruction\":"<<edge.instruction
                <<",\"eliminated\":"<<(edge.eliminated?"true":"false")<<'}';
        }
        output<<"]},\"unusedPureValues\":[";
        for(std::size_t j=0;j<f.unused_values.size();++j){if(j)output<<',';const auto& r=f.unused_values[j];
            output<<"{\"instruction\":"<<r.instruction<<",\"temporary\":"<<r.result<<'}';}
        output<<"],\"loopInvariants\":[";
        for(std::size_t j=0;j<f.loop_invariants.loops.size();++j){
            if(j)output<<',';const auto& loop=f.loop_invariants.loops[j];
            output<<"{\"header\":"<<loop.header<<",\"instructions\":";numbers(output,loop.instructions);
            output<<",\"constantInstructions\":";numbers(output,loop.constant_instructions);output<<'}';
        }
        const auto& effect=f.effect_summary;
        output<<"],\"memoryEffects\":{\"localReads\":"<<effect.local_reads<<",\"localWrites\":"<<effect.local_writes
            <<",\"unknownReads\":"<<effect.unknown_reads<<",\"unknownWrites\":"<<effect.unknown_writes
            <<",\"calls\":"<<effect.calls<<",\"unknownCalls\":"<<effect.unknown_calls
            <<",\"atomicOperations\":"<<effect.atomic_operations<<",\"mayUnwindCalls\":"<<effect.may_unwind_calls
            <<"},\"blockSchedule\":[";
        for(std::size_t j=0;j<f.schedule.blocks.size();++j){
            if(j)output<<',';const auto& block=f.schedule.blocks[j];output<<"{\"block\":"<<block.block<<",\"batches\":[";
            for(std::size_t k=0;k<block.batches.size();++k){if(k)output<<',';const auto& batch=block.batches[k];
                output<<"{\"barrier\":"<<(batch.barrier?"true":"false")<<",\"instructions\":";numbers(output,batch.instructions);output<<'}';}
            output<<"]}";
        }
        output<<"],\"pointerAlignment\":[";
        for(std::size_t j=0;j<f.pointer_alignment.rows.size();++j){
            if(j)output<<',';const auto& row=f.pointer_alignment.rows[j];
            output<<"{\"temporary\":"<<row.temp<<",\"alignment\":"<<row.alignment<<'}';
        }
        output<<"],\"stackEpochAccesses\":[";
        for(std::size_t j=0;j<f.stack_epochs.size();++j){
            if(j)output<<',';const auto& row=f.stack_epochs[j];
            output<<"{\"instruction\":"<<row.instruction<<",\"temporary\":"<<row.address_temp
                <<",\"allocation\":"<<row.allocation<<",\"restore\":"<<row.restore
                <<",\"block\":"<<row.block<<",\"line\":"<<row.location.line<<",\"column\":"<<row.location.column<<'}';
        }
        output<<"],\"constantBranches\":[";
        for(std::size_t j=0;j<f.branch_facts.branches.size();++j){
            if(j)output<<',';const auto& row=f.branch_facts.branches[j];
            output<<"{\"instruction\":"<<row.instruction<<",\"taken\":"<<row.taken<<",\"untaken\":"<<row.untaken<<'}';
        }
        output<<"],\"cleanupExitPaths\":{\"mayReach\":true,\"truncated\":"<<(f.cleanup_exits.truncated?"true":"false")<<",\"rows\":[";
        for(std::size_t j=0;j<f.cleanup_exits.rows.size();++j) {
            if(j)output<<',';
            const auto& row=f.cleanup_exits.rows[j];
            output<<"{\"origin\":";id_or_null(output,row.origin);
            output<<",\"handler\":";id_or_null(output,row.handler);
            output<<",\"exit\":";id_or_null(output,row.exit);
            output<<",\"block\":";id_or_null(output,row.exit_block);
            output<<",\"kind\":"<<unsigned(row.kind)<<",\"line\":"<<row.location.line<<",\"column\":"<<row.location.column<<'}';
        }
        output<<"]},\"returnSlotEscapes\":[";
        for(std::size_t j=0;j<f.local.return_escapes.size();++j){
            if(j)output<<',';
            const auto& r=f.local.return_escapes[j];
            output<<"{\"instruction\":"<<r.instruction<<",\"temporary\":"<<r.temporary
                  <<",\"slot\":"<<r.slot<<",\"exclusiveOrigin\":"<<(r.exclusive_origin?"true":"false")
                  <<",\"line\":"<<r.location.line<<",\"column\":"<<r.location.column
                  <<",\"columnUnit\":\"byte\",\"source\":";
            quote(output,r.source_file);output<<",\"slotName\":";quote(output,r.slot_name);output<<'}';
        }
        output<<"],\"callEffects\":[";
        for(std::size_t j=0;j<f.local.calls.size();++j){
            if(j)output<<',';
            const auto& r=f.local.calls[j];
            output<<"{\"instruction\":"<<r.instruction<<",\"callee\":"<<r.callee
                  <<",\"boundaryKnown\":"<<(r.boundary_known?"true":"false")
                  <<",\"mayRead\":"<<(r.may_read?"true":"false")
                  <<",\"mayWrite\":"<<(r.may_write?"true":"false")
                  <<",\"mayUnwind\":"<<(r.may_unwind?"true":"false")
                  <<",\"noReturn\":"<<(r.no_return?"true":"false")<<'}';
        }
        output<<"],\"exceptionSites\":[";
        for(std::size_t j=0;j<f.local.exception_sites.size();++j){
            if(j)output<<',';
            const auto& r=f.local.exception_sites[j];
            output<<"{\"instruction\":"<<r.instruction<<",\"opcode\":"<<static_cast<unsigned>(r.opcode)
                  <<",\"line\":"<<r.location.line<<",\"column\":"<<r.location.column<<'}';
        }
        output<<"],\"phiParallelCopies\":[";
        for(std::size_t j=0;j<f.phi_copies.edges.size();++j){
            if(j)output<<',';
            const auto& e=f.phi_copies.edges[j];
            output<<"{\"predecessor\":"<<e.predecessor<<",\"successor\":"<<e.successor
                  <<",\"scratchCount\":"<<e.plan.scratch_count<<",\"copies\":[";
            for(std::size_t k=0;k<e.plan.copies.size();++k){
                if(k)output<<',';
                const auto& r=e.plan.copies[k];
                output<<"{\"kind\":"<<static_cast<unsigned>(r.kind)<<",\"destination\":"<<r.destination
                      <<",\"sourceTemporary\":"<<r.source_temporary<<",\"scratch\":"<<r.scratch
                      <<",\"transferIndex\":"<<r.transfer_index<<'}';
            }
            output<<"]}";
        }
        output<<"],\"pointerOrigins\":{";
        stage_fields(output,f.pointer_origin_stage);
        output<<",\"advisory\":true,\"rounds\":"<<f.pointer_origins.rounds<<",\"rows\":[";
        for(std::size_t j=0;j<f.pointer_origins.rows.size();++j) {
            if(j) output<<',';
            const auto& row=f.pointer_origins.rows[j];
            output<<"{\"temp\":"<<row.temp<<",\"unknown\":"<<(row.unknown?"true":"false")<<",\"origins\":[";
            for(std::size_t k=0;k<row.origins.size();++k) {
                if(k) output<<',';
                const auto& origin=row.origins[k];
                const char* kind=origin.kind==PointerOriginKind::slot?"slot":origin.kind==PointerOriginKind::global?"global":"nullable";
                output<<"{\"kind\":"; quote(output,kind);
                output<<",\"id\":"; id_or_null(output,origin.id); output<<'}';
            }
            output<<"]}";
        }
        output<<"],\"dereferences\":[";
        for(std::size_t j=0;j<f.pointer_dereferences.size();++j) {
            if(j) output<<',';
            const auto& d=f.pointer_dereferences[j];
            output<<"{\"instruction\":"<<d.instruction<<",\"addressTemp\":"; id_or_null(output,d.address_temp);
            output<<",\"kind\":"; quote(output,d.kind==PointerDereferenceKind::explicit_null?"explicit-null":"nullable");
            output<<",\"access\":"; quote(output,d.access==PointerAccessKind::load?"load":"store");
            output<<",\"fileId\":"<<d.location.file<<",\"line\":"<<d.location.line<<",\"column\":"<<d.location.column;
            if(!d.source_file.empty() && d.location.line && d.location.column) { output<<",\"source\":"; quote(output,d.source_file); output<<",\"columnUnit\":\"byte\""; }
            output<<'}';
        }
        output<<"]},\"localInitialization\":{";
        stage_fields(output,f.init_stage);
        output<<",\"advisory\":true,\"slots\":";
        std::vector<std::uint32_t> init_slots;
        for(const auto& partition:f.init_partitions.partitions)
            init_slots.insert(init_slots.end(),partition.fact_to_slot.begin(),partition.fact_to_slot.end());
        numbers(output,init_slots);
        output<<",\"partitions\":[";
        for(std::size_t p=0;p<f.init_partitions.partitions.size();++p) {
            if(p)output<<',';
            output<<"{\"slots\":";numbers(output,f.init_partitions.partitions[p].fact_to_slot);
            if(p<f.partition_results.size()) {
                output<<",\"device\":";quote(output,device_name(f.partition_results[p].used));
                output<<",\"rounds\":"<<f.partition_results[p].rounds;
            }
            output<<'}';
        }
        output<<']';
        output<<",\"diagnostics\":[";
        for(std::size_t j=0;j<f.init_diagnostics.size();++j) {
            if(j) output<<',';
            const auto& d=f.init_diagnostics[j];
            output<<"{\"slot\":"<<d.slot<<",\"instruction\":"<<d.instruction
                  <<",\"fileId\":"<<d.location.file<<",\"line\":"<<d.location.line
                  <<",\"column\":"<<d.location.column;
            if (!d.source_file.empty() && d.location.line && d.location.column) { output<<",\"source\":"; quote(output,d.source_file); output<<",\"columnUnit\":\"byte\""; }
            if (!d.slot_name.empty()) { output<<",\"slotName\":"; quote(output,d.slot_name); }
            output<<"}";
        }
        output<<"]},\"useDef\":{"; stage_fields(output,f.use_def_stage);
        output<<",\"instructionIds\":"; numbers(output,f.use_def_input.instruction_ids); output<<",\"parameterIds\":"; numbers(output,f.use_def_input.parameter_ids);
        output<<",\"uses\":[";
        for(std::size_t i=0;i<f.use_def.uses.size();++i) {
            if(i) output<<',';
            const auto& use=f.use_def.uses[i];
            output<<"{\"value\":"<<use.value_id<<",\"instruction\":";
            id_or_null(output,use.instruction_id<f.use_def_input.instruction_ids.size()?f.use_def_input.instruction_ids[use.instruction_id]:lowir::kNoId);
            output<<",\"definition\":";
            id_or_null(output,use.defining_instruction_id<f.use_def_input.instruction_ids.size()?f.use_def_input.instruction_ids[use.defining_instruction_id]:lowir::kNoId);
            output<<",\"definitionKind\":";
            quote(output,use.defining_instruction_id!=use_def_unresolved?"instruction":
                std::find(f.use_def_input.parameter_ids.begin(),f.use_def_input.parameter_ids.end(),use.value_id)!=f.use_def_input.parameter_ids.end()?"parameter":"unresolved");
            output<<'}';
        }
        output<<"],\"useOffsets\":"; numbers(output,f.use_def.use_offsets); output<<",\"useIndices\":"; numbers(output,f.use_def.use_indices);
        output<<"},\"literalFolds\":{"; stage_fields(output,f.fold_stage); output<<",\"candidateInstructions\":[";
        for(std::size_t i=0;i<f.fold_input.items.size();++i) { if(i) output<<','; output<<f.fold_input.items[i].instruction; }
        output<<"],\"values\":[";
        for(std::size_t i=0;i<f.fold.values.size();++i) {
            if(i) output<<',';
            const auto& value=f.fold.values[i];
            output<<"{\"instruction\":"<<value.instruction<<",\"status\":"; quote(output,fold_status(value.status));
            output<<",\"value\":"; if(value.value) output<<*value.value; else output<<"null"; output<<'}';
        }
        output<<"],\"skippedInstructions\":"; numbers(output,f.skipped_folds);
        output<<",\"skippedReason\":\"outside independent supported integer-literal operations\"";
        output<<"},\"types\":{\"status\":"; quote(output,f.type_error.empty()?"computed":f.signature==lowir::kNoId?"unsupported":"error");
        output<<",\"device\":\"cpu\",\"cpuOnly\":true";
        if(!f.type_error.empty()) { output<<",\"message\":"; quote(output,f.type_error); }
        output<<",\"rows\":[";
        for(std::size_t i=0;i<f.types.size();++i) {
            if(i) output<<',';
            output<<"{\"source\":"; quote(output,source_name(f.types.sources()[i])); output<<",\"index\":"<<f.types.indices()[i]<<",\"definition\":";
            id_or_null(output,f.types.definitions()[i]); output<<",\"kind\":"; quote(output,lowir::spelling(f.types.kinds()[i]));
            output<<",\"byteWidth\":"<<f.types.byte_widths()[i]<<",\"byteAlignment\":"<<f.types.byte_alignments()[i]<<",\"objectSpan\":"<<f.types.object_spans()[i];
            const auto integer=query_lowir_integer_type(f.types.kinds()[i]);
            output<<",\"integerQuery\":{\"supported\":"<<(integer.supported?"true":"false");
            if(integer.supported) {
                output<<",\"bits\":"<<unsigned(integer.value.bits)<<",\"signedness\":";
                quote(output,f.types.kinds()[i]==lowir::TypeKind::I64?"neutral":integer.value.sign==LowIrIntegerSign::signed_integer?"signed":"unsigned");
            }
            output<<"}}";
        }
        output<<"]}}";
    }
    output<<"]}\n"; return static_cast<bool>(output);
}
} }
