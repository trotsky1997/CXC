// SPDX-License-Identifier: Apache-2.0
// Value-domain observations are independent of loans. In particular,
// enum-only translation units need no dummy view or consumer.
private:
    struct EnumBudget {
        size_t steps=0,names=0,rows=0;
        bool truncated=false;
        bool step(unsigned depth) {
            if(depth>48||++steps>65536)truncated=true;
            return !truncated;
        }
    };
    struct Labels {
        std::unordered_map<uint64_t,uint32_t> values;
        uint32_t fallback=kNoLocation;
    };
    // Case constants have already undergone the switch's actual promotions.
    // Keep nested switches separate. Unsupported ranges/control must never
    // allow a partial set of labels to stand in for a complete one.
    static bool collect_cases(const syntax::Stmt* stmt,Labels& labels,EnumBudget& budget,unsigned depth) {
        using namespace syntax;
        if(!stmt)return true;
        if(!budget.step(depth))return false;
        while(stmt->kind==StmtKind::Case||stmt->kind==StmtKind::Default||stmt->kind==StmtKind::Labeled) {
            if(!budget.step(depth))return false;
            if(stmt->kind==StmtKind::Case) {
                const auto& c=static_cast<const CaseStmt&>(*stmt);
                if(c.range_end||!c.value||!c.value->facts||!c.value->facts->conversion||
                   !labels.values.emplace(c.converted,c.location).second)return false;
            } else if(stmt->kind==StmtKind::Default)labels.fallback=stmt->location;
            stmt=LabelBody(*stmt);
            if(!stmt)return false;
        }
        switch(stmt->kind) {
        case StmtKind::Compound:
            for(auto* item:static_cast<const CompoundStmt&>(*stmt).items)
                if(!collect_cases(item,labels,budget,depth+1))return false;
            return true;
        case StmtKind::If: {
            const auto& test=static_cast<const IfStmt&>(*stmt);
            return collect_cases(RuntimeThen(test),labels,budget,depth+1)&&
                   collect_cases(RuntimeElse(test),labels,budget,depth+1);
        }
        case StmtKind::Switch: case StmtKind::Expression: case StmtKind::Declaration:
        case StmtKind::Return: case StmtKind::Throw: case StmtKind::Break: case StmtKind::Continue:
        case StmtKind::Goto: return true;
        default:return false;
        }
    }
    void enum_row(std::ostream& out,uint32_t function_id,const syntax::ConditionalLoopStmt& sw,
                  EnumBudget& budget) const {
        using editor_dump_detail::WriteString;
        const auto* cond=sw.condition.expression;
        const auto* facts=cond?cond->facts:nullptr;
        if(!facts||!facts->type)return;
        const auto* type=facts->type->canonical;
        if(type->kind!=TypeKind::Enum||!type->entity||type->entity->kind!=EntityKind::Enum)return;
        const auto* en=static_cast<const EnumEntity*>(type->entity);
        const auto* definition=en->definition;
        if(budget.rows>=128){budget.truncated=true;return;}
        if(budget.rows++)out<<',';
        out<<"{\"functionId\":"<<function_id<<",\"switch\":";point(out,sw.location);
        out<<",\"condition\":";point(out,cond->location);
        out<<",\"enumOrigin\":";point(out,definition?definition->location:kNoLocation);
        out<<",\"enumName\":";
        if(en->name&&en->name->length<=256)
            editor_dump_detail::WriteStringBytes(out,en->name->spelling,en->name->length);
        else out<<"null";
        const auto skip=[&](const char* reason) {
            out<<",\"unknown\":";WriteString(out,reason);out<<'}';
        };
        const auto* conversion=facts->conversion;
        IntegralKind promoted{},base{};
        if(!en->defined||!definition||!definition->has_body||!en->underlying||!conversion||
           !conversion->target||!IntegralKindOf(conversion->target,promoted)||promoted.bits>64||
           !IntegralKindOf(en->underlying,base)||base.bits>64||facts->flags&kUserConverted)
            return skip("untracked-enum-domain");
        const auto members=definition->enumerators;
        if(members.size>256||budget.names+members.size>1024) {
            budget.truncated=true;
            return skip("enum-budget");
        }
        budget.names+=members.size;
        Labels labels;
        if(!collect_cases(sw.body,labels,budget,0))return skip("untracked-case-labels");
        // Omitted enumerators do not necessarily occur in the ordinary
        // expression table. Resolve them from the enum's own bindings.
        std::unordered_map<const Identifier*,uint64_t> values;
        const auto* scope=en->scoped?en->scope:en->owner;
        if(!scope)return skip("untracked-enum-scope");
        for(auto* b=scope->bindings;b&&values.size()<members.size;b=b->next) {
            if(!budget.step(0))return skip("enum-budget");
            if(b->kind!=BindingKind::Enumerator||!b->entity||b->entity->kind!=EntityKind::Enumerator)continue;
            const auto* e=static_cast<const EnumeratorEntity*>(b->entity);
            if(e->enumeration!=en)continue;
            if(e->value_dependent||e->extended_value||!e->name||e->name->length>256)
                return skip("untracked-enumerator");
            values.emplace(e->name,ConvertIntegral(e->value.bits,promoted));
        }
        for(const auto& member:members)
            if(!values.count(member.name))return skip("untracked-enumerator");
        out<<",\"unknown\":null,\"default\":";point(out,labels.fallback);
        out<<",\"enumerators\":[";
        bool first=true,missing=false;
        for(const auto& member:members) {
            if(!first)out<<',';
            first=false;
            const auto bits=values.find(member.name)->second;
            const auto match=labels.values.find(bits);
            out<<"{\"name\":";
            editor_dump_detail::WriteStringBytes(out,member.name->spelling,member.name->length);
            out<<",\"declaration\":";point(out,member.location);
            out<<",\"valueBits\":\""<<bits<<"\",\"case\":";
            point(out,match==labels.values.end()?kNoLocation:match->second);
            const bool absent=match==labels.values.end()&&labels.fallback==kNoLocation;
            out<<",\"missing\":"<<(absent?"true":"false")<<'}';
            if(absent)missing=true;
        }
        out<<"],\"issue\":"<<(missing?"\"missing-enumerator\"":"null")<<'}';
    }
    void scan_switches(std::ostream& out,uint32_t fn,const syntax::Stmt* stmt,
                       EnumBudget& budget,unsigned depth) const {
        using namespace syntax;
        if(!stmt||!budget.step(depth))return;
        while(const auto* body=LabelBody(*stmt)) {
            if(!budget.step(depth))return;
            stmt=body;
        }
        switch(stmt->kind) {
        case StmtKind::Compound:
            for(const auto* item:static_cast<const CompoundStmt&>(*stmt).items) {
                scan_switches(out,fn,item,budget,depth+1);
                if(budget.truncated)return;
            }
            break;
        case StmtKind::If: {
            const auto& test=static_cast<const IfStmt&>(*stmt);
            scan_switches(out,fn,RuntimeThen(test),budget,depth+1);
            scan_switches(out,fn,RuntimeElse(test),budget,depth+1);
            break;
        }
        case StmtKind::Switch: case StmtKind::While: {
            const auto& selection=static_cast<const ConditionalLoopStmt&>(*stmt);
            if(stmt->kind==StmtKind::Switch)enum_row(out,fn,selection,budget);
            scan_switches(out,fn,selection.body,budget,depth+1);
            break;
        }
        case StmtKind::For:scan_switches(out,fn,static_cast<const ForStmt&>(*stmt).body,budget,depth+1);break;
        case StmtKind::Do:scan_switches(out,fn,static_cast<const DoStmt&>(*stmt).body,budget,depth+1);break;
        case StmtKind::RangeFor:scan_switches(out,fn,static_cast<const RangeForStmt&>(*stmt).body,budget,depth+1);break;
        default:break;
        }
    }
    void write_enum_checks(std::ostream& out,const std::vector<const Entity*>& entities) const {
        EnumBudget budget;
        out<<",\"enumCoverage\":{\"switches\":[";
        for(auto* entity:entities) {
            const auto* fn=function(entity);
            if(!fn||!id(fn)||!fn->defined||fn->templated||!fn->body||fn->body->try_block)continue;
            scan_switches(out,id(fn),fn->body->body,budget,0);
            if(budget.truncated)break;
        }
        out<<"],\"truncated\":"<<(budget.truncated?"true":"false")<<'}';
    }
