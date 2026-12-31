// SPDX-License-Identifier: Apache-2.0
// A nullary, namespace-qualified T&& prototype used only in an unevaluated
// call expression. Both the substituted condition and the selected alias
// must spell the exact same operation on the same parameter positions.
    const Scope* invoke_namespace(const Scope* lexical,const NameComponent& name,uint32_t limit=0) {
        if(!invoke_component(name,0)||!isolated_at(lexical,limit))return nullptr;
        const auto* e=graph_.names.find(lexical,name.identifier);
        const auto* b=e?e->type:nullptr;
        if(!b||b->kind!=BindingKind::Namespace||b->introduced_by_using||b->declared_in!=lexical||
           b->name!=name.identifier||(limit&&(!b->ordinal||b->ordinal>limit))||
           !b->entity||b->entity->kind!=EntityKind::Namespace)return nullptr;
        const auto* ns=static_cast<const NamespaceEntity*>(b->entity);
        return !ns->is_inline&&nominations_after(ns->inline_members,limit)&&ns->scope&&ns->scope->parent==lexical&&
            ns->scope->entity==ns?ns->scope:nullptr;
    }
    const FunctionEntity* invocation_operand(const Expr* expr,const Scope* scope,const Identifier* id,uint32_t limit=0) {
        if(!expr||expr->kind!=ExprKind::Call||!step(expr->location))return nullptr;
        const auto* call=static_cast<const CallExpr*>(expr);
        const auto* n=expected_id(call->callee);
        if(!n||n->global||n->typename_keyword||n->dependent_qualifier||n->components.size!=3||
           !call->arguments.empty()||!invoke_component(n->last(),1)||
           !selector_written_type_arg(n->last().arguments[0],id))return nullptr;
        for(const auto* s=scope;s!=graph_.global;s=s->parent)
            if(!s||!step(expr->location)||!isolated_at(s,limit)||graph_.names.find(s,n->components[0].identifier))return nullptr;
        const auto* top=invoke_namespace(graph_.global,n->components[0],limit);
        const auto* ns=invoke_namespace(top,n->components[1],limit);
        const auto* entry=isolated_at(ns,limit)?graph_.names.find(ns,n->last().identifier):nullptr;
        const auto* b=entry&&entry->functions&&!entry->functions->next?entry->functions->binding:nullptr;
        const auto* fn=function(b);
        const auto* h=fn?HeadOf(fn):nullptr;
        if(!h||h->count!=1||!h->parameters||!h->parameters[0]||!template_patterns_.contains(fn)||
           template_patterns_.at(fn)||fn->owner!=ns||fn->name!=n->last().identifier||b->introduced_by_using||
           (limit&&(!b->ordinal||b->ordinal>limit))||b->declared_in!=ns||b->hidden||b->invisible||!same_type(b->type,fn->type)||fn->defined||fn->body||
           fn->member||fn->used||fn->definition_demanded||fn->demand_node||fn->demands||fn->last_demand||
           fn->deleted||fn->internal_linkage||fn->c_linkage||fn->is_operator||fn->default_arguments||
           !fn->nothrow||fn->noexcept_pending||graph_.throw_specification(fn)||fn->builtin!=BuiltinFunction::None||
           !fn->type||fn->type->kind!=TypeKind::Function||fn->type->param_count||fn->type->variadic)return nullptr;
        const auto* ret=fn->type->element;
        return ret&&ret->kind==TypeKind::RValueReference&&same_type(ret->element,h->parameters[0]->type)?fn:nullptr;
    }
    const FunctionEntity* invoke_decltype(const TypeId* w,const Type* ty,const Scope* scope,const TemplateHead* h,uint32_t limit) {
        if(!w||w->specifiers.size!=1||w->specifiers[0].kind!=DeclSpecKind::Decltype||
           !selector_empty_declarator(w->declarator)||!ty||ty->cv||ty->kind!=TypeKind::TemplateParameter||
           !ty->entity||ty->entity->kind!=EntityKind::TemplateParameter||!checked_type(ty))return nullptr;
        const auto* e=w->specifiers[0].operand;
        const auto* p=static_cast<const TemplateParameterEntity*>(ty->entity);
        if(!e||e->kind!=ExprKind::Call||p->non_type||p->template_template||p->pack||p->qualifier||p->pending||
           p->expression!=e||p->expression_scope!=scope||p->canonical!=p||!same_type(ty,p->type))return nullptr;
        const auto& call=static_cast<const CallExpr&>(*e);
        if(call.arguments.size!=1||!call.arguments[0]||call.arguments[0]->kind!=ExprKind::PackExpansion)return nullptr;
        const auto* expansion=static_cast<const PackExpansionExpr*>(call.arguments[0]);
        const auto* fn=invocation_operand(call.callee,scope,h->parameters[0]->name,limit);
        return fn&&invocation_operand(expansion->pattern,scope,h->parameters[1]->name,limit)==fn?fn:nullptr;
    }
    bool invoke_decltypes(const ClassEntity* cls,const TypeId* w,const Type* value,const AliasDecl& alias) {
        const auto* f=cls->templ;
        const auto* fn=invoke_decltype(w,value,f->definition_parameters,f->head,f->definition_ordinal);
        if(!fn||fn!=invoke_decltype(alias.type,alias.declared->type,cls->scope,f->head,f->definition_ordinal))return false;
        invoke_probes_.insert(fn);
        return true;
    }
    static bool invoke_member(const TypeId* t,const Identifier* id,const Identifier* member) {
        const auto* n=invocation_name(t);
        return n&&n->typename_keyword&&!n->global&&n->components.size==2&&invoke_component(n->components[0],0)&&
            n->components[0].identifier==id&&invoke_component(n->last(),0)&&n->last().identifier==member;
    }
    static const BuiltinTraitExpr* invoke_trait(const Expr* e,GnuTrait kind,unsigned count) {
        e=bare(e);
        const auto* tr=e&&e->kind==ExprKind::BuiltinTrait?static_cast<const BuiltinTraitExpr*>(e):nullptr;
        return tr&&!tr->operand&&tr->trait==kind&&tr->types.size==count?tr:nullptr;
    }
    bool invoke_return_test(const Expr* e,const TemplateHead* head,const Identifier* member) {
        const auto* either=expected_binary(e,TokenKind::OP_LOR);
        const auto* both=either?expected_binary(either->right,TokenKind::OP_LAND):nullptr;
        if(!both||!member)return false;
        const auto* u=bare(both->right);
        if(!u||u->kind!=ExprKind::Unary||static_cast<const UnaryExpr*>(u)->op!=TokenKind::OP_LNOT)return false;
        const auto* tmp=invoke_trait(static_cast<const UnaryExpr*>(u)->operand,GnuTrait::ReferenceConvertsFromTemporary,2);
        const auto* discard=invoke_trait(either->left,GnuTrait::IsVoid,1);
        const auto* implicit=invoke_trait(both->left,GnuTrait::IsConvertible,2);
        const auto* result=head->parameters[0]->name;
        const auto* call=head->parameters[1]->name;
        return discard&&implicit&&tmp&&expected_param_name(invocation_name(discard->types[0]),result)&&
            invoke_member(implicit->types[0],call,member)&&expected_param_name(invocation_name(implicit->types[1]),result)&&
            expected_param_name(invocation_name(tmp->types[0]),result)&&invoke_member(tmp->types[1],call,member);
    }
    bool invoke_conversion(const ClassEntity* cls,const BaseSpecifier& base,const ClassEntity* predicate,
                           const TypeId* written,const TemplateParameterEntity* p) {
        const auto* f=cls->templ;const auto* call=f->head->parameters[1];
        if(!invoke_base(base,true)||base.name->components.size!=1||!invoke_component(base.name->last(),1)||
           !invoke_member(written,call->name,p->name)||!p->qualifier||p->expression||
           !same_type(p->qualifier,call->type)||p->canonical->name!=p->name||
           !same_type(p->canonical->qualifier,p->qualifier))return false;
        const auto& arg=base.name->last().arguments[0];
        if(arg.type||arg.pack||!invoke_return_test(arg.expression,f->head,p->name))return false;
        const auto* b=invoke_import(cls,base.name->last().identifier);
        const auto it=checked_boolean_aliases_.find(b);
        const auto* c=invocation_instance(graph_.logical_or_bases.find(&base),2);
        if(!c||it==checked_boolean_aliases_.end()||it->second!=predicate||c->templ->pattern!=predicate)return false;
        const auto* bt=c->templ->arguments[0];const auto* v=c->templ->arguments[1];
        if(!bt||bt->kind!=TypeKind::Fundamental||bt->cv||bt->fundamental!=FundamentalType::Bool||
           !v||v->kind!=TypeKind::TemplateParameter||v->cv||!v->entity||
           v->entity->kind!=EntityKind::TemplateParameter||!checked_type(bt)||!checked_type(v))return false;
        const auto* dep=static_cast<const TemplateParameterEntity*>(v->entity);
        return dep->non_type&&!dep->template_template&&!dep->pack&&!dep->qualifier&&!dep->pending&&
            dep->expression==arg.expression&&dep->expression_scope==f->definition_parameters&&
            dep->canonical==dep&&same_type(v,dep->type)&&(!dep->value_type||same_type(bt,dep->value_type));
    }
