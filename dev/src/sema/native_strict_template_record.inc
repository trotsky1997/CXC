// SPDX-License-Identifier: Apache-2.0
// Inert class templates use the analyzer's actual primary. Do not request
// a layout, constraint result, specialization or implicit special member.
    const ClassEntity* inert_record_primary(const TemplateDecl& t,const Scope* owner,const ClassSpecifier* w,
                                            uint32_t count,bool allow_partials=false) {
        if(!owner||owner->kind!=ScopeKind::Namespace||!t.parameters||t.parameters->parameters.size!=count||
           t.kind!=DeclKind::Template||!w||w->key!=TokenKind::KW_STRUCT||w->final||w->has_base_clause||
           !w->bases.empty()||w->attributes||w->pack||w->storage||!plain_name(w->name)||w->name->qualified())return nullptr;
        const auto* entry=graph_.names.find(owner,w->name->last().identifier);
        const auto* tag=entry?entry->tag:nullptr;
        if(!tag||!IsClassTemplate(tag)||entry->type!=tag||entry->value||tag->introduced_by_using||
           tag->declared_in!=owner||!tag->entity||tag->entity->kind!=EntityKind::Class)return nullptr;
        const auto* c=static_cast<const ClassEntity*>(tag->entity);
        const auto* f=c->templ;
        const auto* h=f?f->head:nullptr;
        if(!h||h->count!=count||h->trailing_pack!=count||!h->parameters||!NativeStrictTemplateAudit::unconstrained(analyzer_,h)||
           f->role!=TemplateRole::Template||f->pattern||f->definition!=w||!f->definition_parameters||
           f->definition_parameters->parent!=owner||f->definition_state!=FactState::NotStarted||
           (!allow_partials&&(f->partials||f->partial_positions))||f->partial||f->explicit_specialization||
           f->explicit_instantiation||f->extern_instantiation||f->alias_stand_in||f->binding||f->arguments||f->argument_count||
           c->owner!=owner||!c->scope||c->scope->kind!=ScopeKind::Class||c->scope->entity!=c||
           c->scope->parent!=f->definition_parameters||c->scope->directives||c->name!=w->name->last().identifier||
           c->key!=w->key||!same_type(tag->type,c->type)||ClassOf(c->type)!=c||c->type->cv||
           c->layout!=FactState::NotStarted||!c->complete||c->anonymous||c->dynamic||c->polymorphic||
           c->bases||c->base_count||c->dependent_bases||c->has_conversion_functions||c->inherits_constructors||
           c->members_initialized||c->pack||c->packed||c->may_alias||c->alignment_request)return nullptr;
        for(uint32_t i=0;i<count;++i) {
            const auto* p=h->parameters[i];
            if(!step(t.location)||!selector_type_head(t.parameters->parameters[i],p,f->definition_parameters,i,false,
               h->defaults?h->defaults[i]:nullptr,h->default_values?h->default_values[i]:nullptr)||
               p->owner!=f->definition_parameters||graph_.names.find(c->scope,p->name))return nullptr;
        }
        return c;
    }
    bool inert_record_field(const Decl* d,const DataMember* m,const ClassEntity* c,uint32_t i) {
        if(!d||d->kind!=DeclKind::Simple||!m||m->ordinal!=i||m->access!=Access::Public||m->bit_field||
           m->packed||m->overlapping||!m->variable||m->variable->kind!=EntityKind::Variable)return false;
        const auto& field=static_cast<const SimpleDecl&>(*d);
        const auto* p=c->templ->head->parameters[i];
        if(field.attributes||field.decomposition||field.declarators.size!=1||field.specifiers.size!=1||
           field.specifiers[0].kind!=DeclSpecKind::Name||!expected_param_name(field.specifiers[0].name,p->name))return false;
        const auto& x=field.declarators[0];
        const auto* b=x.declared;
        const auto* v=static_cast<const VariableEntity*>(m->variable);
        const auto* e=v->name?graph_.names.find(c->scope,v->name):nullptr;
        return !x.initializer&&probe_name(x.declarator,b,c->scope,false)&&e&&e->value==b&&
            b->kind==BindingKind::Variable&&b->entity==v&&b->name==v->name&&b->access==Access::Public&&
            binding_identity(b)&&v->owner==c->scope&&v->member&&!v->is_static&&!v->is_mutable&&
            !v->member_initializer&&!v->alignment_request&&v->data_member==m&&same_type(v->type,p->type);
    }
    // Match the reference to the checked dependent variable, never its
    // value. Lookup starts at the class, through the enclosing head.
    const VariableEntity* record_default_operand(const Expr* e,const ClassEntity* c,const Identifier* argument) {
        if(!e||e->kind!=ExprKind::Unary||e->facts)return nullptr;
        const auto& neg=static_cast<const UnaryExpr&>(*e);
        if(neg.op!=TokenKind::OP_LNOT||!neg.operand||neg.operand->kind!=ExprKind::Id||neg.operand->facts)return nullptr;
        const auto* n=expected_id(neg.operand);
        if(!n||n->global||n->typename_keyword||n->dependent_qualifier||n->components.size!=2)return nullptr;
        const auto& first=n->components[0];
        const auto& last=n->last();
        if(first.kind!=NameComponentKind::Identifier||first.template_keyword||first.has_arguments||
           last.kind!=NameComponentKind::Identifier||last.template_keyword||!last.has_arguments||
           last.arguments.size!=1||!selector_written_type_arg(last.arguments[0],argument)||
           graph_.names.find(c->scope,first.identifier)||graph_.names.find(c->scope->parent,first.identifier))return nullptr;
        const auto* entry=graph_.names.find(c->owner,first.identifier);
        const auto* b=entry?entry->type:nullptr;
        if(!b||entry->value||b->kind!=BindingKind::Namespace||b->declared_in!=c->owner||b->introduced_by_using||
           !b->entity||b->entity->kind!=EntityKind::Namespace)return nullptr;
        const auto* ns=static_cast<const NamespaceEntity*>(b->entity);
        if(!ns->scope||ns->scope->parent!=c->owner||ns->is_inline||ns->inline_members)return nullptr;
        const auto* found=graph_.names.find(ns->scope,last.identifier);
        const auto* value=found?found->value:nullptr;
        if(!value||value->introduced_by_using||value->declared_in!=ns->scope||value->kind!=BindingKind::Variable)return nullptr;
        const auto it=default_probes_.find(value->entity);
        return it!=default_probes_.end()&&it->second==value->entity?it->second:nullptr;
    }
    static bool record_trait(const Expr* e,GnuTrait kind,const Identifier* first,const Identifier* second=nullptr) {
        if(!e||e->facts||e->kind!=ExprKind::BuiltinTrait)return false;
        const auto& trait=static_cast<const BuiltinTraitExpr&>(*e);
        if(trait.trait!=kind||trait.operand||trait.types.size!=(second?2u:1u))return false;
        for(uint32_t i=0;i<trait.types.size;++i) {
            const auto* t=trait.types[i];
            if(!t||t->specifiers.size!=1||t->specifiers[0].kind!=DeclSpecKind::Name||
               !expected_param_name(t->specifiers[0].name,i?second:first))return false;
            if(i&&kind==GnuTrait::ReferenceConstructsFromTemporary) {
                if(!cast_reference_declarator(t->declarator,TokenKind::OP_LAND,true,false))return false;
            }else if(!selector_empty_declarator(t->declarator))return false;
        }
        return true;
    }
    bool record_conditions(const ClassEntity* c,const TemplateHead* inner,const Expr* condition,const Expr* clause) {
        const auto* either=expected_binary(condition,TokenKind::OP_LOR);
        if(!either||condition->facts||!clause||clause->facts)return false;
        const Expr* terms[4]={};
        terms[0]=clause;
        for(unsigned i=inner?3:1;i;--i) {
            const auto* op=expected_binary(terms[0],TokenKind::OP_LAND);
            if(!op||!op->right||!op->left||!step(op->location))return false;
            terms[i]=op->right;terms[0]=op->left;
        }
        const VariableEntity* probe=nullptr;
        for(unsigned i=0;i<2;++i) {
            const auto* outer=c->templ->head->parameters[i]->name;
            const auto* source=inner?inner->parameters[i]->name:nullptr;
            const auto* expr=i?either->right:either->left;
            if(!record_trait(terms[i],GnuTrait::IsConstructible,outer,source))return false;
            if(!inner) {
                const auto* v=record_default_operand(expr,c,outer);
                if(!v||(i&&v!=probe))return false;
                probe=v;
                continue;
            }
            const auto* guard=terms[i+2];
            if(!expr||expr->kind!=ExprKind::Unary||expr->facts||guard->kind!=ExprKind::Unary||guard->facts)return false;
            const auto& conversion=static_cast<const UnaryExpr&>(*expr);
            const auto& lifetime=static_cast<const UnaryExpr&>(*guard);
            if(conversion.op!=TokenKind::OP_LNOT||lifetime.op!=TokenKind::OP_LNOT||
               !record_trait(conversion.operand,GnuTrait::IsConvertible,source,outer)||
               !record_trait(lifetime.operand,GnuTrait::ReferenceConstructsFromTemporary,outer,source))return false;
        }
        return true;
    }
    // Each qualified forwarding call must denote the same pair of
    // verified overloads, one for each reference category.
    const Identifier* record_forward(const Expr* e,const Scope* owner,const Scope* scope,
                                     const Identifier* type,const Identifier* parameter) {
        if(!e||e->kind!=ExprKind::Call||e->facts||e->adl_only)return nullptr;
        const auto& call=static_cast<const CallExpr&>(*e);
        const auto* callee=call.callee;
        if(!callee||callee->kind!=ExprKind::Id||callee->facts||callee->adl_only||call.arguments.size!=1)return nullptr;
        const auto* arg=call.arguments[0];
        if(!arg||arg->kind!=ExprKind::Id||arg->facts||!unqualified_id(arg,parameter))return nullptr;
        const auto* n=expected_id(callee);
        if(!direct_namespace_qualification(n,owner,scope,e->location))return nullptr;
        const auto& id=n->last();
        if(id.kind!=NameComponentKind::Identifier||id.template_keyword||!id.has_arguments||id.arguments.size!=1||
           !selector_written_type_arg(id.arguments[0],type))return nullptr;
        const auto* entry=graph_.names.find(owner,id.identifier);
        const ClassEntity* transform=nullptr;
        unsigned seen=0;
        for(const auto* node=entry?entry->functions:nullptr;node;node=node->next) {
            const auto* f=function(node->binding);
            const auto it=inert_functions_.find(f);
            if(!step(e->location)||!f||f->owner!=owner||node->binding->introduced_by_using||
               it==inert_functions_.end()||it->second.role!=InertRole::Forward||
               (transform&&transform!=it->second.transform))return nullptr;
            transform=it->second.transform;
            const auto bit=f->type->params[0]->kind==TypeKind::LValueReference?1u:2u;
            if(seen&bit)return nullptr;
            seen|=bit;
        }
        return seen==3?id.identifier:nullptr;
    }
    bool record_constructor_head(const TemplateDecl* td,const ClassEntity* c,const FunctionEntity* f) {
        const auto* inner=HeadOf(f);
        const auto* scope=f->template_parameters;
        if(!td)return !inner&&!scope&&!f->templated;
        if(td->kind!=DeclKind::Template||!td->parameters||td->parameters->parameters.size!=2||
           !f->templated||!inner||inner->count!=2||inner->trailing_pack!=2||!inner->parameters||
           !inner->defaults||!inner->default_scopes||inner->argument_defaults||!scope||
           scope->parent!=c->scope||f->templ->trailing_result||f->templ->definition_type)return false;
        for(unsigned i=0;i<2;++i) {
            const auto* outer=c->templ->head->parameters[i];
            const auto* p=inner->parameters[i];
            if(inner->default_scopes[i]!=scope||graph_.names.find(scope,outer->name)||
               !selector_type_head(td->parameters->parameters[i],p,scope,i,false,inner->defaults[i],
                 inner->default_values?inner->default_values[i]:nullptr,outer->name)||p->owner!=scope)return false;
        }
        return true;
    }
    bool record_constructor(const ClassEntity* c,const SpecialMemberDecl& d,const TemplateDecl* td) {
        const auto* b=d.declared;
        const auto* f=function(b);
        const auto* fn=d.declarator;
        if(!inert_record_member(c,b,f,d.location)||!f->constructor||!record_constructor_head(td,c,f))return false;
        const auto* t=f->type;
        if(!same_type(t,f->signature)||t->kind!=TypeKind::Function||t->cv||t->function_cv||t->variadic||
           t->target!=target_model::Target::Linux||!scalar(t->element,true)||!IsVoid(t->element)||
           t->param_count!=(td?2u:0u)||(td&&!t->params)||d.attributes||!d.definition||d.initializer||
           d.specifiers.size!=2||d.specifiers[0].kind!=DeclSpecKind::Keyword||d.specifiers[0].keyword!=TokenKind::KW_CONSTEXPR||
           d.specifiers[1].kind!=DeclSpecKind::Keyword||d.specifiers[1].keyword!=TokenKind::KW_EXPLICIT||
           !fn||fn->attributes||fn->abstract||fn->nested||fn->pack!=PackPosition::None||!fn->pointers.empty()||
           fn->suffixes.size!=1||fn->name!=d.name||!expected_param_name(d.name,c->name))return false;
        const auto* condition=d.specifiers[1].operand;
        const auto& suffix=fn->suffixes[0];
        const auto* params=f->parameters;
        const auto* guard=RequiresClause(&suffix);
        if(!condition||!guard||suffix.qualifiers.size!=1||suffix.parameters!=params||
           !params||params->has_defaults||params->ellipsis||params->parameters.size!=t->param_count)return false;
        const auto* parent=td?f->template_parameters:c->scope;
        const auto* pred=NativeStrictTemplateAudit::constructor(analyzer_,f,condition,parent);
        const auto* proto=pred?pred->prototype:nullptr;
        if(!pred||pred->kind!=EntityKind::ConstraintPredicate||pred->head!=HeadOf(f)||
           pred->owner!=c->scope||pred->parameters!=f->template_parameters||pred->definition||
           pred->trailing!=guard||pred->location!=guard->location||pred->type_constraint_count||
           pred->normalization_state!=FactState::NotStarted||pred->normalized||
           !scalar(pred->type)||pred->type->fundamental!=FundamentalType::Bool||!checked_type(pred->type)||
           !checked_type(pred->this_type)||pred->this_type->kind!=TypeKind::Pointer||
           !same_type(pred->this_type->element,c->type)||!proto||proto->kind!=ScopeKind::Function||
           proto->parent!=parent||proto->entity||proto==f->scope||
           !record_conditions(c,HeadOf(f),condition,guard))return false;
        const auto* scope=f->scope;
        const auto* block=scope?scope->children:nullptr;
        const auto& body=d.body;
        if(!scope||scope->kind!=ScopeKind::Function||scope->entity!=f||scope->parent!=parent||
           !block||block->kind!=ScopeKind::Block||block->parent!=scope||block->next_sibling||
           block->bindings||block->children||f->body!=&body||body.try_block||body.reserved_call||
           !body.body||!body.body->items.empty()||body.body->function_body_syntax||
           !body.ctor_initializer||body.ctor_initializer->initializers.size!=2)return false;
        const auto* actual=scope->bindings;
        const auto* prototype=proto->bindings;
        const Identifier* helper=nullptr;
        for(unsigned i=0;i<2;++i) {
            const auto& init=body.ctor_initializer->initializers[i];
            const auto* field=(i?c->last_member:c->members)->variable->name;
            if(!expected_param_name(init.name,field)||init.braced||init.pack||init.list||
               init.arguments.size!=(td?1u:0u))return false;
            if(!td)continue;
            const auto* p=HeadOf(f)->parameters[i];
            const auto* x=params->parameters[i];
            const auto* type=t->params[i];
            if(!x||x->default_argument||x->explicit_object||x->specifiers.size!=1||
               x->specifiers[0].kind!=DeclSpecKind::Name||!expected_param_name(x->specifiers[0].name,p->name)||
               !cast_reference_declarator(x->declarator,TokenKind::OP_LAND,false,false)||
               !checked_type(type)||type->kind!=TypeKind::RValueReference||type->cv||!same_type(type->element,p->type))return false;
            const auto* name=x->declarator->name->last().identifier;
            if(!exchange_parameter(scope,actual,name,type)||!actual->dependent||!exchange_parameter(proto,prototype,name,type)||
               graph_.names.find(scope,p->name)||graph_.names.find(proto,c->templ->head->parameters[i]->name))return false;
            const auto* target=record_forward(init.arguments[0],c->owner,scope,p->name,name);
            if(!target||(i&&target!=helper))return false;
            helper=target;actual=actual->next;prototype=prototype->next;
        }
        return !actual&&!prototype;
    }
    bool inert_template_record(const TemplateDecl& t,const Scope* owner) {
        if(summaries_||unexpected_enrolled_||expected_provider_witness_||allocation_role_||analyzer_.c_source()||
           !t.declaration||t.declaration->kind!=DeclKind::Class)return false;
        const auto& d=static_cast<const ClassDecl&>(*t.declaration);
        const auto* w=d.specifier.kind==DeclSpecKind::Class?d.specifier.class_specifier:nullptr;
        if(!w||(w->members.size!=6&&w->members.size!=8))return false;
        const auto* c=inert_record_primary(t,owner,w,2);
        if(!c||c->empty||!c->user_declared_constructor||!c->not_aggregate||c->member_count!=2||
           !c->members||c->members->next!=c->last_member||!c->last_member||c->last_member->next)return false;
        const auto& m=w->members;
        for(const auto* item:m)if(!item||!step(item->location))return false;
        for(unsigned i=0;i<2;++i) {
            if(m[i]->kind!=DeclKind::Alias||!selector_member(c,static_cast<const AliasDecl&>(*m[i]),c->templ->head->parameters[i])||
               !inert_record_field(m[i+2],i?c->last_member:c->members,c,i))return false;
        }
        if(m[4]->kind!=DeclKind::SpecialMember||m[5]->kind!=DeclKind::Template)return false;
        const auto& first=static_cast<const SpecialMemberDecl&>(*m[4]);
        const auto& td=static_cast<const TemplateDecl&>(*m[5]);
        if(!td.declaration||td.declaration->kind!=DeclKind::SpecialMember)return false;
        const auto& second=static_cast<const SpecialMemberDecl&>(*td.declaration);
        if(!record_constructor(c,first,nullptr)||!record_constructor(c,second,&td)||
           !first.declared->name||first.declared->name!=second.declared->name)return false;
        if(m.size==8&&(!record_comparison(m[6],c,TokenKind::OP_EQ)||!record_comparison(m[7],c,TokenKind::OP_LT)))return false;
        const auto* entry=graph_.names.find(c->scope,first.declared->name);
        const auto* overload=entry?entry->functions:nullptr;
        if(!overload||!overload->next||overload->next->next||
           !((overload->binding==first.declared&&overload->next->binding==second.declared)||
             (overload->binding==second.declared&&overload->next->binding==first.declared))||
           !inert_class_templates_.insert(c).second)return false;
        ++out_.lookup_identity_checks;
        return true;
    }
