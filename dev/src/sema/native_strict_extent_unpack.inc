// SPDX-License-Identifier: Apache-2.0
// Accept only Helper(T(&a)[N], Sequence<I...>) returning R<CV<T>,N>
// with one pack expansion in its sole aggregate member. Match the
// unnamed parameter with the actual dependent alias cache entry.
    bool extent_index_pack(const FunctionEntity* f,const TemplateParameterEntity* pack) {
        const auto* b=f->scope->bindings->next;
        const auto* type=f->type->params[1];
        const auto* arg=f->parameters->parameters[1];
        // Unnamed parameters have an owning parameter entity but do not
        // introduce an entry in the function's name table.
        if(!b||b->name||b->next||b->kind!=BindingKind::Parameter||!b->dependent||b->declared_in||
           !b->entity||b->entity->kind!=EntityKind::Parameter||b->entity->name||b->entity->owner!=f->scope||
           !same_type(b->type,b->entity->type)||!same_type(b->type,type)||!checked_type(type)||
           type->kind!=TypeKind::Class||type->cv||!arg||arg->declarator||arg->default_argument||
           arg->explicit_object||arg->specifiers.size!=1||arg->specifiers[0].kind!=DeclSpecKind::Name)return false;
        const auto* n=arg->specifiers[0].name;
        const auto* a=extent_provider(n,f->template_parameters,f->definition_ordinal,1);
        const auto* provider=sequence_.index;
        if(!a||a->entity!=provider||a->kind!=BindingKind::TypeAlias||a->introduced_by_using||
           !sequence_value(n->last().arguments[0],pack->name,true))return false;
        const auto* c=ClassOf(type);
        const auto* t=c?c->templ:nullptr;
        if(!t||t->pattern!=sequence_.list||!t->dependent||t->argument_count!=2||!t->arguments||
           !same_type(t->arguments[0],sequence_.size)||!sequence_pack(t->arguments[1],1,pack)||
           !same_type(NativeStrictTemplateAudit::existing_alias(analyzer_,provider,t->arguments[1]),type))return false;
        if(!sequence_.expected.contains(c)&&!sequence_form(type,sequence_.list,0))return false;
        if(sequence_.requests.at(provider)>=UINT8_MAX-1) {
            unknown(n->location,"saturated alias requests for fixed extent");return false;
        }
        return sequence_consume(provider);
    }
    bool extent_unpack(const FunctionEntity* f,const TemplateHead* h,const Expr* e,
                       const Identifier* id,ExtentConversion& x) {
        const auto* cast=extent_cast(e,1);
        const auto* n=cast?cast->type[0].name:nullptr;
        const auto* block=f->scope->children;
        const auto* b=extent_provider(n,block,f->definition_ordinal,2);
        if(!b||b->introduced_by_using||!IsClassTemplate(b)||b->entity->kind!=EntityKind::Class||
           !extent_index_pack(f,h->parameters[2]))return false;
        x.record=static_cast<const ClassEntity*>(b->entity);
        const auto it=extent_readers_.find(x.record);
        const auto& a=n->last().arguments;
        const auto* cv=extent_cv(a[0],block,f->definition_ordinal,h->parameters[0]->name);
        if(it==extent_readers_.end()||!it->second.writable||!same_type(it->second.width,sequence_.size)||
           !inert_class_templates_.contains(x.record)||!invoke_tag(x.record,sequence_.owner,n->last())||
           !cv||
           !sequence_value(a[1],h->parameters[1]->name))return false;
        const auto* member=cast->braced->elements[0];
        if(!member||member->kind!=ExprKind::BracedInit)return false;
        const auto* list=static_cast<const BracedInitList*>(member);
        if(!extent_list(list,1))return false;
        const auto* init=list->elements[0];
        if(!init||init->kind!=ExprKind::PackExpansion||init->facts)return false;
        const auto* item=static_cast<const PackExpansionExpr*>(init)->pattern;
        if(item&&item->kind==ExprKind::Call) {
            const auto& call=static_cast<const CallExpr&>(*item);
            if(item->facts||call.arguments.size!=1||
               !imported_move(call.callee,sequence_.owner,block,f->definition_ordinal))return false;
            item=call.arguments[0];
            x.move=true;
        }
        return extent_operand_at(item,id,h->parameters[2]->name)&&
            extent_result_use(x.record,n->last().location,cv,h);
    }
