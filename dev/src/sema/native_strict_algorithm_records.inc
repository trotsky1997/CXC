// SPDX-License-Identifier: Apache-2.0
// A discarded position has no payload. Both constructors must be inert:
// a defaulted default constructor and an unnamed forwarding pack whose
// parameter and argument expansion cannot execute a user function.
    bool algorithm_empty(const ClassDecl& d) {
        const auto* w=d.specifier.class_specifier;
        const auto* c=algorithm_callable(w,2,true);
        if(!c||!w->members[0]||!w->members[1]||w->members[0]->kind!=DeclKind::SpecialMember||
           w->members[1]->kind!=DeclKind::Template)return false;
        const auto& t=static_cast<const TemplateDecl&>(*w->members[1]);
        if(!t.declaration||t.declaration->kind!=DeclKind::SpecialMember||TemplateConstraint(t)||
           !algorithm_constructor(c,static_cast<const SpecialMemberDecl&>(*w->members[0]),nullptr)||
           !algorithm_constructor(c,static_cast<const SpecialMemberDecl&>(*t.declaration),&t))return false;
        alg_.empty=c;
        ++alg_.next;
        ++out_.lookup_identity_checks;
        return true;
    }
    bool algorithm_constructor(const ClassEntity* c,const SpecialMemberDecl& d,const TemplateDecl* t) {
        const auto* b=d.declared;
        const auto* f=function(b);
        const auto* a=d.declarator;
        if(d.attributes||d.specifiers.size!=1||!search_word(d.specifiers[0],TokenKind::KW_CONSTEXPR)||
           !view_method_type(b,f,a,false,c,t!=nullptr,true,0,!t)||!f->constructor||f->is_static||!f->has_implicit_object()||
           b->access!=Access::Public||d.name!=a->name||!expected_param_name(d.name,c->name)||
           !a->pointers.empty()||!f->nothrow||!f->exception_spec||f->deleted||f->is_explicit||
           f->type->param_count!=unsigned(t!=nullptr)||f->type->function_cv||f->parameters->has_defaults||
           f->defaulted==bool(t)||!IsVoid(f->type->element)||!explicit_abi_supported(f)||
           !access_.methods.insert(f).second)return false;
        if(!t)return !d.definition&&d.initializer&&d.initializer->kind==InitializerKind::Default&&
            !d.initializer->expression&&d.initializer->arguments.empty()&&!d.body.body&&!f->definition_location;
        const auto* h=HeadOf(f);
        const auto* scope=f->template_parameters;
        if(!t->parameters||t->parameters->parameters.size!=1||!t->parameters->parameters[0]||
           !t->parameters->parameters[0]->pack||!h||h->count!=1||!h->parameters||h->trailing_pack||
           !scope||scope->parent!=c->scope||scope->directives||!NativeStrictTemplateAudit::unconstrained(analyzer_,h)||
           !shape_named_pack(*t,h,scope,0)||!d.definition||d.initializer||f->body!=&d.body||
           f->definition_location!=d.location+1||f->definition_ordinal!=b->ordinal||d.body.ctor_initializer||!d.body.body->items.empty()||
           !f->scope->children||f->scope->children->bindings||f->scope->children->next_sibling)return false;
        const auto* p=f->parameters->parameters[0];
        const auto* q=p?p->declarator:nullptr;
        const auto* x=f->type->params[0];
        if(!q||q->abstract||q->name||q->pack!=PackPosition::BeforeName||q->nested||q->attributes||
           q->c_prototype_star||q->c_nested_type_attributes||!q->suffixes.empty()||q->pointers.size!=1||
           p->specifiers.size!=1||!view_named(p->specifiers[0],h->parameters[0]->name)||p->default_argument||
           p->explicit_object||!checked_type(x)||x->kind!=TypeKind::Expansion||x->cv||!checked_type(x->element)||
           x->element->kind!=TypeKind::RValueReference||x->element->cv||!same_type(x->element->element,h->parameters[0]->type))return false;
        const auto& pointer=q->pointers[0];
        return pointer.kind==TokenKind::OP_LAND&&!pointer.alternative&&!pointer.class_name&&
            pointer.cv.empty()&&!pointer.atomic;
    }
    bool algorithm_output(const TemplateDecl& t) {
        const auto& d=static_cast<const ClassDecl&>(*t.declaration);
        if(d.specifier.kind!=DeclSpecKind::Class)return false;
        const auto* w=d.specifier.class_specifier;
        const auto* c=inert_record_primary(t,access_.owner,w,2);
        if(!c||w->members.size!=2||c->member_count!=2||!c->members||!c->members->next||
           c->members->next!=c->last_member||c->last_member->next||c->destructor||c->user_declared_constructor||
           !inert_record_field(w->members[0],c->members,c,0)||
           !inert_record_field(w->members[1],c->members->next,c,1)||!inert_class_templates_.insert(c).second)
            return false;
        alg_.output=c;
        ++alg_.next;
        ++out_.lookup_identity_checks;
        return true;
    }
    bool algorithm_alias(const TemplateDecl& t) {
        const auto& d=static_cast<const AliasDecl&>(*t.declaration);
        const auto* a=endpoint_alias(d,access_.owner,2);
        if(!a||a->stand_in||!a->type||a->type->kind!=TypeKind::Class||a->type->cv||
           t.parameters->parameters.size!=2||!shape_pattern_head(t,a->head,a->head->parameters[0]->owner,
               access_.owner,access_.owner))return false;
        const auto* form=ClassOf(a->type);
        if(!record_formation(alg_.output,invocation_name(d.type),form,a->head,true,true)||
           !record_formations_.emplace(form,0).second)return false;
        alg_.alias=a;
        ++alg_.next;
        ++out_.lookup_identity_checks;
        return true;
    }
