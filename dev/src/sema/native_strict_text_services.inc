// SPDX-License-Identifier: Apache-2.0
// A checked, dormant static byte service may use one of the same C
// declarations as a query. Match its argument bindings, conditional and
// return conversions to the unique recorded use, before deduplication.
    bool query_bridge(const Query& q,const Analyzer::NativeFunctionUse& u,bool compare) {
        using A=QueryAtom;
        const auto* f=u.caller;
        const auto* g=u.target;
        const auto* x=u.expression;
        if(!f||!g||!deferred_byte_operations_.contains(f)||!f->member||!f->is_static||
           !f->owner||f->owner->kind!=ScopeKind::Class||!f->owner->entity||
           f->owner->entity->kind!=EntityKind::Class||
           !unit_serviced_.contains(static_cast<const ClassEntity*>(f->owner->entity))||
           !f->scope||!f->nothrow||f->used||f->definition_demanded||
           !f->demands||f->demands!=f->last_demand||f->demands->next||!f->demands->call||
           f->demands->function!=g||
           !f->body||!f->body->body||f->body->body->items.size!=1||!f->type||
           !same_type(f->type->element,g->type->element)||f->type->param_count!=(compare?3u:1u)||
           !x||!x->facts||x->kind!=ExprKind::Call||!u.call||writer_selected(x)!=g||
           !query_node(q,x,ExprKind::Call,compare?A::Int:A::Size,compare?A::Int:A::Size,!compare,g))return false;
        const auto* result=inert_return(f->body->body->items[0]);
        const auto* b=f->scope->bindings;
        const auto& call=static_cast<const CallExpr&>(*x);
        const auto* name=expected_id(call.callee);
        if(!name||name->components.size!=2||name->last().identifier!=g->name||
           !element_namespace(f->scope,name,q.services,1)||!query_lookup(q.services,g,true)||
           call.arguments.size!=f->type->param_count)return false;
        for(unsigned j=0;j<call.arguments.size;++j) {
            if(!b||!b->entity||b->kind!=BindingKind::Parameter||!binding_identity(b)||
               b->declared_in!=f->scope||b->entity->owner!=f->scope||
               !same_type(f->type->params[j],b->entity->type)||
               !query_name(q,call.arguments[j],b->entity,j==2?A::Size:A::Read,
                           j==2?A::Size:(compare?A::Bytes:A::Read),true))return false;
            if(j==2) {
                if(!query_node(q,result,ExprKind::Conditional,A::Int,A::Int,true))return false;
                const auto& v=static_cast<const ConditionalExpr&>(*result);
                if(v.then_expr!=x||!query_number(q,v.else_expr,0,A::Int)||
                   !query_name(q,v.condition,b->entity,A::Size,A::Bool))return false;
            }
            b=b->next;
        }
        return !b&&(compare||result==x);
    }
    bool query_service_edges(const Query& q) {
        const auto* uses=analyzer_.native_function_uses();
        if(!uses||uses->size()>budget_||q.calls!=4)return false;
        budget_-=uses->size();
        const FunctionEntity* bridges[2]={};
        unsigned mask=0;
        for(const auto& u:*uses) {
            const bool compare=u.target==q.compare;
            if(!compare&&u.target!=q.measure)continue;
            if(!u.call||!u.caller||!u.expression||writer_selected(u.expression)!=u.target)return false;
            if(u.caller==q.f) {
                unsigned bit=0;
                for(unsigned i=0;i<4;++i)if(q.sites[i]==u.expression)bit|=1u<<i;
                if(!bit||(bit&(bit-1))||(mask&bit))return false;
                mask|=bit;
            }else {
                auto& slot=bridges[compare];
                if(slot||!query_bridge(q,u,compare))return false;
                slot=u.caller;
            }
        }
        if(mask!=15||bool(bridges[0])!=bool(bridges[1])||
           q.compare->odr_use_observations!=3u+bool(bridges[1])||
           q.measure->odr_use_observations!=1u+bool(bridges[0]))return false;
        if(bridges[0]) {
            if(bridges[0]==bridges[1]||bridges[0]->owner!=bridges[1]->owner)return false;
            if(uses->size()>budget_)return false;
            budget_-=uses->size();
            unsigned incoming[2]={};
            bool last[2]={};
            for(const auto& u:*uses) {
                const unsigned i=u.target==bridges[1];
                if(u.target!=bridges[i])continue;
                if(!u.call||!u.caller||!u.expression||writer_selected(u.expression)!=u.target||
                   (!string_body(u.caller)&&!string_access_observed(u)&&!view_instances_.contains(u.caller))||
                   ++incoming[i]>=UINT8_MAX)return false;
                for(const auto* d=u.caller->demands;d;d=d->next) {
                    if(!step(UINT32_MAX))return false;
                    if(d->function==u.target&&d->call&&d==u.target->demand_node)last[i]=true;
                }
            }
            for(unsigned j=0;j<2;++j)
                if(incoming[j]!=bridges[j]->odr_use_observations||bool(incoming[j])!=last[j]||
                   bool(incoming[j])!=bool(bridges[j]->demand_node))return false;
            out_.dormant_text_bridges={bridges[0],bridges[1]};
        }
        return true;
    }
