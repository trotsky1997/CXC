#include "lowir_facts.hpp"
#include "index_range_batch.hpp"
#include <algorithm>
#include <limits>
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
} // namespace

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

} } // namespace cxc::gpu_compile
