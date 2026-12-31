// SPDX-License-Identifier: Apache-2.0
// Included in toolchain.cpp while the complete source graph, lowering
// identities and freshly constructed Program are available together.
struct StrictByteSource {
    using Kind=cxc::gpu_compile::NativeByteKind;
    using Function=sema::FunctionEntity;
    using Plan=sema::NativeStrictBytePlan;
    using Observed=lower::ProgramLowering::IntegerOperationIdentity;
    const Plan& plan;
    std::unordered_map<const Function*,uint32_t> functions;
    enum class What : uint8_t { literal,call,aggregate };
    struct Site {const Function* owner;What what;const Function* target;const std::string* bytes=nullptr;};
    std::unordered_map<const syntax::Expr*,Site> pending;
    using Slot=lower::ProgramLowering::ObjectSlotIdentity;
    std::unordered_map<const syntax::Expr*,const sema::VariableEntity*> bindings;
    std::unordered_map<const sema::VariableEntity*,Slot> locals;
    explicit StrictByteSource(const Plan& source):plan(source){}

    Kind kind(const sema::Type* t) const {
        using T=sema::TypeKind;
        if(!t||!t->canonical||t->cv||t->target!=target_model::Target::Linux)return Kind::unknown;
        if(t->kind==T::Class&&t->entity==plan.record&&t->canonical==plan.record->type->canonical)
            return Kind::record;
        if(t->kind==T::Enum) {
            for(const auto* e:plan.enumerations)if(e&&e->canonical==t->canonical)return Kind::byte;
            return Kind::unknown;
        }
        if(t->kind==T::Pointer&&t->element&&t->element->kind==T::Fundamental&&
           t->element->cv==sema::kConst&&t->element->fundamental==FundamentalType::Char)
            return Kind::text;
        if(t->kind!=T::Fundamental)return Kind::unknown;
        if(t->fundamental==FundamentalType::UnsignedInt)return Kind::u32;
        if(t->fundamental==FundamentalType::Bool)return Kind::boolean;
        if(t->fundamental==FundamentalType::UnsignedChar)return Kind::byte;
        return Kind::unknown;
    }
    bool layout(StrictByte& g) const {
        const auto* cls=plan.record;
        if(!cls||!cls->type||!cls->scope||cls->scope->entity!=cls||!cls->complete||
           cls->type->transparent_union()||cls->key!=TokenKind::KW_STRUCT||cls->bases||cls->base_count||
           cls->dynamic||cls->packed||cls->pack||cls->may_alias||cls->contains_volatile_or_union||
           cls->contains_volatile||cls->member_count!=6||cls->layout!=sema::FactState::Done||
           cls->size!=6||cls->alignment!=1||plan.fields.size()!=6)return false;
        auto& row=g.table.record;
        g.table.record_id=0;row.bytes=cls->size;row.alignment=cls->alignment;
        const auto* m=cls->members;
        for(unsigned j=0;j<6;++j,m=m->next) {
            if(!m||m!=plan.fields[j]||m->ordinal!=j||m->access!=sema::Access::Public||
               m->offset!=8*j||m->packed||m->bit_field||m->overlapping||!m->variable||
               m->variable->owner!=cls->scope||m->variable->kind!=sema::EntityKind::Variable||
               !m->variable->name||kind(m->variable->type)!=Kind::byte)return false;
            const auto* v=static_cast<const sema::VariableEntity*>(m->variable);
            if(!v->member||v->is_static||v->is_mutable||v->data_member!=m)return false;
            row.fields.push_back(m->ordinal);row.offsets.push_back(m->offset/8);
        }
        return !m&&plan.fields.back()==cls->last_member;
    }

    bool prepare(StrictByte& g,NativeStrictReport& report,
                 const std::unordered_set<const Function*>& checked) {
        if(plan.enumerations.empty()||plan.functions.empty()||plan.functions.size()>=64||
           !g.table.functions.empty()||!g.by_index.empty()||plan.aggregates.empty()||plan.calls.size()>32768||
           plan.aggregates.size()>32768||plan.literals.empty()||plan.literals.size()>4096||
           report.byte_unit.source_functions||!layout(g))return false;
        for(uint32_t i=0;i<plan.functions.size();++i) {
            const auto* f=plan.functions[i];
            if(!f||!checked.count(f)||!functions.emplace(f,i).second)return false;
        }
        for(const auto& c:plan.calls)
            if(!c.expression||!functions.count(c.caller)||!functions.count(c.callee)||
               !pending.emplace(c.expression,Site{c.caller,What::call,c.callee}).second)return false;
        for(const auto& a:plan.aggregates)
            if(a.record!=plan.record||!a.expression||!functions.count(a.function)||
               !pending.emplace(a.expression,Site{a.function,What::aggregate,nullptr}).second)return false;
        for(const auto& local:plan.locals) {
            auto it=pending.find(local.initializer);
            if(!local.variable||it==pending.end()||it->second.what!=What::call||
               it->second.owner!=local.function||!local.variable->type||
               local.variable->type->cv!=sema::kConst||local.variable->type->entity!=plan.record||
               !bindings.emplace(local.initializer,local.variable).second)return false;
        }
        std::size_t remaining=65536;
        for(const auto& b:plan.literals) {
            if(!b.expression||!functions.count(b.function)||b.bytes.empty()||b.bytes.size()>=remaining||
               b.bytes.find('\0')!=std::string::npos||
               !pending.emplace(b.expression,Site{b.function,What::literal,nullptr,&b.bytes}).second)return false;
            remaining-=b.bytes.size()+1;
        }
        auto& n=report.byte_unit;
        n.source_functions=functions.size();n.source_inputs=plan.inputs;
        n.source_calls=plan.calls.size();n.source_aggregates=plan.aggregates.size();
        n.source_literals=plan.literals.size();n.source_switches=plan.switches;
        n.source_cases=plan.cases;n.source_returns=plan.returns;
        return true;
    }
    bool definition(const Function* f,uint32_t index,lowir::SymbolId id,const lowir::Program& p,StrictByte& g) {
        const auto* t=f->type->canonical;
        const auto& fn=p.functions[index];
        if(!functions.count(f)||!fn.body||!f->scope||!f->body||!f->defined||t->variadic||
           !t->params||!t->param_count||t->param_count>2||fn.body->parameter_count!=t->param_count||
           !g.by_index.emplace(index,id).second)return false;
        cxc::gpu_compile::NativeByteFunction row;
        row.signature=fn.signature;row.source=functions.at(f);row.result=kind(t->element);
        if(row.result==Kind::unknown)return false;
        // Bind the same entities in the same order, including equal-width
        // parameters and boolean/enum values that both lower to U8.
        for(const auto* b=f->scope->bindings;b;b=b->next) {
            if(b->kind!=sema::BindingKind::Parameter)continue;
            const auto n=row.parameters.size();
            if(n>=t->param_count||!b->entity||b->entity->kind!=sema::EntityKind::Parameter||
               b->entity->owner!=f->scope||!b->entity->type||
               b->entity->type->canonical!=t->params[n]->canonical)return false;
            const auto k=kind(t->params[n]);
            if(k!=Kind::byte)return false;
            row.parameters.push_back(k);
        }
        return row.parameters.size()==t->param_count&&g.table.functions.emplace(id,std::move(row)).second;
    }

    bool finish(const std::unordered_map<const Function*,uint32_t>& emitted,
                const lower::ProgramLowering& lowering,const lowir::Program& p,
                std::vector<Observed>& sites,StrictByte& g,NativeStrictReport& report) {
        // No ambient or unbound bodies, foreign symbols or generic scalar
        // sites. The single generated helper is recovered from lowering's
        // class-keyed cache, never by a string suffix or a signature search.
        auto& table=g.table.functions;
        if(emitted.size()!=functions.size()||table.size()!=functions.size()||
           sites.size()!=pending.size()||p.functions.size()!=functions.size()+1)return false;
        const auto helper=lowering.existing_aggregate_symbol(plan.record,6);
        if(helper>=p.symbols.size())return false;
        const auto& symbol=p.symbols[helper];
        if(symbol.kind!=lowir::SymbolKind::FunctionDefinition||symbol.detail>=p.functions.size()||
           symbol.metadata.binding!=ir_model::SBM_INTERNAL||symbol.metadata.object||
           symbol.metadata.visibility!=ir_model::SV_DEFAULT||!symbol.name||symbol.name>=p.names.size()||
           !g.by_index.emplace(symbol.detail,helper).second)return false;
        const auto& body=p.functions[symbol.detail];
        if(!body.body||body.signature>=p.signatures.size()||body.body->parameter_count!=7)return false;
        cxc::gpu_compile::NativeByteFunction row;
        row.source=static_cast<uint32_t>(functions.size());row.signature=body.signature;
        row.aggregate=true;row.result=Kind::none;row.parameters.assign(7,Kind::byte);row.parameters[0]=Kind::receiver;
        if(!table.emplace(helper,std::move(row)).second)return false;
        std::unordered_map<uint32_t,std::size_t> constants;
        std::unordered_set<uint64_t> unique;
        for(const auto& actual:sites) {
            const auto it=pending.find(actual.expression);
            if(it==pending.end()||!actual.body||actual.instruction>=actual.body->instructions.size())return false;
            const auto& site=it->second;
            if(!emitted.contains(site.owner))return false;
            const auto id=emitted.at(site.owner);
            if(!table.contains(id)||id>=p.symbols.size()||p.symbols[id].detail>=p.functions.size()||
               p.functions[p.symbols[id].detail].body.get()!=actual.body||
               !unique.insert((uint64_t(id)<<32)|actual.instruction).second)return false;
            const auto& ins=actual.body->instructions[actual.instruction];
            if(site.what==What::literal) {
                if(ins.op!=lowir::Opcode::Addr||ins.sub||!site.bytes||
                   !ins.ops[0].is(lowir::ValueKind::Symbol)||ins.ops[0].index>=p.symbols.size())return false;
                const auto target=ins.ops[0].index;
                const auto& value=p.symbols[target];
                if(!value.name||value.name>=p.names.size()||!p.names.length(value.name)||
                   p.names.length(value.name)>4096||value.metadata.object)return false;
                table.at(id).literals.push_back({actual.instruction,target,*site.bytes});
                auto& literals=report.byte_unit.literals;
                auto pos=constants.emplace(target,literals.size());
                const std::string payload=*site.bytes+'\0';
                if(pos.second)literals.push_back({"@"+std::string(p.spelling(value.name),p.names.length(value.name)),payload,0});
                else if(literals.at(pos.first->second).bytes!=payload)return false;
            } else {
                if(site.target&&!emitted.contains(site.target))return false;
                const auto target=site.target?emitted.at(site.target):helper;
                if(!table.contains(target)||ins.op!=lowir::Opcode::Call||
                   !ins.ops[0].is(lowir::ValueKind::Symbol)||ins.ops[0].index!=target)return false;
                const auto bound=bindings.find(actual.expression);
                if(bound!=bindings.end()) {
                    const auto& ir=*actual.body;
                    if(table.at(target).result!=Kind::record||ins.next>=ir.instructions.size())return false;
                    const auto& copy=ir.instructions[ins.next];
                    const auto address=copy.ops[1];
                    if(copy.op!=lowir::Opcode::CopyObject||copy.immediate!=6||
                       !copy.ops[0].is(lowir::ValueKind::Temp)||copy.ops[0].index!=ins.result||
                       !address.is(lowir::ValueKind::Temp)||address.index>=ir.temps.size()||
                       ir.temps[address.index].def>=ir.instructions.size())return false;
                    const auto& root=ir.instructions[ir.temps[address.index].def];
                    const auto slot=root.ops[0];
                    if(root.op!=lowir::Opcode::Addr||!slot.is(lowir::ValueKind::Slot)||
                       slot.index>=ir.slots.size()||ir.slots[slot.index].type!=lowir::Type::object(6,0)||
                       !locals.emplace(bound->second,Slot{bound->second,&ir,slot.index}).second)return false;
                    bindings.erase(bound);
                }
                table.at(id).calls.push_back({actual.instruction,target,table.at(target).source});
            }
            pending.erase(it);
        }
        if(!pending.empty()||!bindings.empty()||locals.size()!=plan.locals.size())return false;
        // Only after one-to-one reconciliation. No selected
        // expression is allowed to disappear into a second proof mode.
        using Role=native::NativeStrictArithmeticRole;
        g.abi.byte_domain=true;
        for(const auto& [id,f]:table)
            g.abi.functions.push_back({id,f.aggregate?Role::ByteAggregate:f.result==Kind::record?
                Role::ByteRecord:f.result==Kind::text?Role::ByteText:Role::ByteScalar});
        sites.clear();
        report.abi_source_symbols.push_back({helper,"@"+std::string(p.spelling(symbol.name)),0,
                                            symbol.metadata.binding,symbol.metadata.visibility});
        report.runtime_function_indices.push_back(symbol.detail);
        ++report.functions;
        return true;
    }
};

// Collect the verified text and its exact relocation ledger while final
// section offsets and the selected LowIR owner identities are both live.
// The SDK independently decodes the serialized ELF using this evidence.
bool record_byte_machine(const native::object::ObjectFile& object,
                         const native::ObjectStats& stats,
                         const native::NativeStrictMachineResult& machine,
                         NativeStrictReport& report) {
    using namespace native::object;
    auto& g=report.byte_unit;
    if(!machine.supported()||!g.source_functions||!stats.pruned_machine_symbols.empty()||
       stats.retained_machine_ranges.size()!=g.lowir_functions||
       machine.arithmetic_functions!=g.lowir_functions||machine.transfer_plan_checks!=g.lowir_functions||
       machine.direct_transfer_checks!=g.lowir_calls||machine.aggregate_calls!=g.lowir_aggregate_calls||
       machine.output_copies!=g.lowir_copies||machine.unsigned_divisions||machine.left_shifts||
       machine.right_shifts||machine.pair_entries||machine.pair_copies||
       machine.pair_arguments||machine.pair_returns||machine.pair_results)return false;
    std::unordered_set<std::string> names;
    std::size_t bytes=0;
    for(const auto& r:stats.retained_machine_ranges) {
        const auto& sym=object.symbols[r.object_symbol];
        const auto& sec=object.sections[r.section];
        const auto* name=object.symbol_name(r.object_symbol);
        if(!r.size||r.size>(1u<<20)-bytes||!names.insert(name).second)return false;
        bytes+=r.size;
        g.machine_groups+=sym.binding==Binding::Weak;
        g.functions.push_back({name,std::string(reinterpret_cast<const char*>(sec.bytes.data()+r.offset),r.size),
                               static_cast<unsigned>(sym.binding)});
        for(const auto& rel:sec.relocations) {
            if(rel.offset<r.offset||rel.offset-r.offset>=r.size)continue;
            if(rel.addend!=-4||rel.offset-r.offset+4>r.size||rel.symbol>=object.symbols.size()||
               g.references.size()>=32768)return false;
            if(rel.type==R_X86_64_PC32) {
                ++g.machine_literals;
                g.machine_literal_bytes+=object.symbols[rel.symbol].size;
            } else if(rel.type==R_X86_64_PLT32)++g.machine_calls;
            else return false;
            g.references.push_back({name,object.symbol_name(rel.symbol),uint32_t(rel.offset-r.offset),rel.type});
        }
    }
    g.machine_functions=g.functions.size();g.verified=true;
    return report.byte_unit_machine_proved();
}
