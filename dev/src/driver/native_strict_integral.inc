// SPDX-License-Identifier: Apache-2.0
// Included in toolchain.cpp while the complete source graph, lowering
// identities and freshly constructed Program are available together.
struct StrictIntegralSource {
    using Kind=cxc::gpu_compile::NativeIntegralKind;
    using Function=sema::FunctionEntity;
    using Plan=sema::NativeStrictIntegralPlan;
    using Observed=lower::ProgramLowering::IntegerOperationIdentity;
    const Plan& plan;
    std::unordered_map<const Function*,uint32_t> functions;
    enum class What : uint8_t { operation,call,aggregate };
    struct Site {const Function* owner;What what;const Function* target;};
    std::unordered_map<const syntax::Expr*,Site> pending;
    explicit StrictIntegralSource(const Plan& source):plan(source){}

    Kind kind(const sema::Type* t) const {
        using T=sema::TypeKind;
        if(!t||!t->canonical||t->cv||t->target!=target_model::Target::Linux)return Kind::unknown;
        if(t->kind==T::Class&&t->entity==plan.record&&t->canonical==plan.record->type->canonical)
            return Kind::record;
        if(t->kind==T::Enum&&t->canonical==plan.enumeration->canonical)return Kind::op;
        if(t->kind==T::LValueReference&&t->element&&t->element->kind!=T::LValueReference) {
            const auto r=kind(t->element);
            return r==Kind::record?Kind::out_record:r==Kind::word?Kind::out_word:Kind::unknown;
        }
        if(t->kind!=T::Fundamental)return Kind::unknown;
        switch(t->fundamental) {
        case FundamentalType::Bool:return Kind::boolean;
        case FundamentalType::UnsignedInt:return Kind::u32;
        case FundamentalType::UnsignedLongInt:return Kind::word;
        default:return Kind::unknown;
        }
    }

    bool prepare(StrictIntegral& g,NativeStrictReport& report,
                 const std::unordered_set<const Function*>& checked) {
        if(!plan.record||!plan.enumeration||!plan.enumeration->canonical||plan.functions.empty()||
           plan.functions.size()>=64||!g.table.functions.empty()||!g.by_index.empty()||
           plan.aggregates.empty()||plan.operations.size()>32768||plan.calls.size()>32768||
           plan.aggregates.size()>32768||report.integral.source_functions)return false;
        StrictPairSource identity;
        StrictPairs records;
        if(!identity.record(plan.record->type,records,g.table.record_id)||
           records.contracts.records.size()!=1)return false;
        g.table.record=records.contracts.records.at(g.table.record_id);
        if(g.table.record.layout!=cxc::gpu_compile::NativePairLayout::u64_bool)return false;
        for(uint32_t i=0;i<plan.functions.size();++i) {
            const auto* f=plan.functions[i];
            if(!f||!checked.count(f)||!functions.emplace(f,i).second)return false;
        }
        for(const auto& c:plan.calls)
            if(!c.expression||!functions.count(c.caller)||!functions.count(c.callee)||
               !pending.emplace(c.expression,Site{c.caller,What::call,c.callee}).second)return false;
        for(const auto& a:plan.aggregates)
            if(!a.expression||!functions.count(a.function)||
               !pending.emplace(a.expression,Site{a.function,What::aggregate,nullptr}).second)return false;
        for(const auto& b:plan.operations)
            if(!b.expression||!functions.count(b.function)||
               !pending.emplace(b.expression,Site{b.function,What::operation,nullptr}).second)return false;
        auto& n=report.integral;
        n.source_functions=functions.size();n.source_inputs=plan.inputs;n.source_outputs=plan.outputs;
        n.source_calls=plan.calls.size();n.source_aggregates=plan.aggregates.size();
        n.source_forwarded=plan.forwarded;n.source_switches=plan.switches;n.source_cases=plan.cases;
        n.source_operations=plan.operations.size();n.source_returns=plan.returns;n.source_assignments=plan.assignments;
        return true;
    }

    bool definition(const Function* f,uint32_t index,lowir::SymbolId id,const lowir::Program& p,StrictIntegral& g) {
        const auto* t=f->type->canonical;
        const auto& fn=p.functions[index];
        if(!functions.count(f)||!fn.body||!f->scope||!f->body||!f->defined||t->variadic||
           !t->params||!t->param_count||t->param_count>6||fn.body->parameter_count!=t->param_count||
           !g.by_index.emplace(index,id).second)return false;
        cxc::gpu_compile::NativeIntegralFunction row;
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
            if(k==Kind::unknown)return false;
            row.parameters.push_back(k);
        }
        return row.parameters.size()==t->param_count&&g.table.functions.emplace(id,std::move(row)).second;
    }

    static bool operation(const syntax::Expr* expr,const lowir::Instruction& i) {
        using B=lowir::BinaryOp;
        if(!expr||!expr->facts||i.flags||i.extra_count)return false;
        if(expr->kind==syntax::ExprKind::Cast)
            return i.op==lowir::Opcode::Convert&&i.sub==uint8_t(lowir::ConvertOp::Trunc)&&
                i.type==lowir::Type::scalar(lowir::TypeKind::U32)&&
                lowir::convert_source_type(i)==lowir::Type::scalar(lowir::TypeKind::I64);
        if(expr->kind!=syntax::ExprKind::Binary||i.op!=lowir::Opcode::Binary||
           i.type!=lowir::Type::scalar(lowir::TypeKind::I64))return false;
        const auto sub=static_cast<B>(i.sub);
        switch(static_cast<const syntax::BinaryExpr*>(expr)->op) {
        case TokenKind::OP_PLUS:return sub==B::Add;
        case TokenKind::OP_MINUS:return sub==B::Sub;
        case TokenKind::OP_STAR:return sub==B::Mul;
        case TokenKind::OP_DIV:return sub==B::UDiv;
        case TokenKind::OP_MOD:return sub==B::UMod;
        case TokenKind::OP_AMP:return sub==B::And;
        case TokenKind::OP_BOR:return sub==B::Or;
        case TokenKind::OP_XOR:return sub==B::Xor;
        case TokenKind::OP_LSHIFT:return sub==B::Shl;
        case TokenKind::OP_RSHIFT:return sub==B::UShr;
        default:return false;
        }
    }

    bool finish(const std::unordered_map<const Function*,uint32_t>& emitted,
                const lower::ProgramLowering& lowering,const lowir::Program& p,
                std::vector<Observed>& sites,StrictIntegral& g,NativeStrictReport& report) {
        // No ambient or unbound bodies, foreign symbols or generic scalar
        // sites. The single generated helper is recovered from lowering's
        // class-keyed cache, never by a string suffix or a signature search.
        auto& table=g.table.functions;
        if(emitted.size()!=functions.size()||table.size()!=functions.size()||
           sites.size()!=pending.size()||p.functions.size()!=functions.size()+1)return false;
        const auto helper=lowering.existing_aggregate_symbol(plan.record,2);
        if(helper>=p.symbols.size())return false;
        const auto& symbol=p.symbols[helper];
        if(symbol.kind!=lowir::SymbolKind::FunctionDefinition||symbol.detail>=p.functions.size()||
           symbol.metadata.binding!=ir_model::SBM_INTERNAL||symbol.metadata.object||
           symbol.metadata.visibility!=ir_model::SV_DEFAULT||!symbol.name||symbol.name>=p.names.size()||
           !g.by_index.emplace(symbol.detail,helper).second)return false;
        const auto& body=p.functions[symbol.detail];
        if(!body.body||body.signature>=p.signatures.size()||body.body->parameter_count!=3)return false;
        cxc::gpu_compile::NativeIntegralFunction row;
        row.source=static_cast<uint32_t>(functions.size());row.signature=body.signature;
        row.aggregate=true;row.result=Kind::none;row.parameters={Kind::receiver,Kind::word,Kind::boolean};
        if(!table.emplace(helper,std::move(row)).second)return false;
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
            if(site.what==What::operation) {
                if(!operation(actual.expression,ins)||!g.operations[id].insert(actual.instruction).second)return false;
            } else {
                if(site.target&&!emitted.contains(site.target))return false;
                const auto target=site.target?emitted.at(site.target):helper;
                if(!table.contains(target)||ins.op!=lowir::Opcode::Call||
                   !ins.ops[0].is(lowir::ValueKind::Symbol)||ins.ops[0].index!=target)return false;
                table.at(id).calls.push_back({actual.instruction,target,table.at(target).source});
            }
            pending.erase(it);
        }
        if(!pending.empty())return false;
        // Only after one-to-one reconciliation. No selected integer
        // operation is allowed to disappear into a second proof mode.
        sites.clear();
        report.abi_source_symbols.push_back({helper,"@"+std::string(p.spelling(symbol.name)),0,
                                            symbol.metadata.binding,symbol.metadata.visibility});
        report.runtime_function_indices.push_back(symbol.detail);
        ++report.functions;
        return true;
    }
};
