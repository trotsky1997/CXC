// SPDX-License-Identifier: Apache-2.0
// Inert class templates use the analyzer's actual primary. Do not request
// a layout, constraint result, specialization or implicit special member.
    enum class CallableRecord { None, VoidDefault, Reference };
    const ClassEntity* inert_record_primary(const TemplateDecl& t,const Scope* owner,const ClassSpecifier* w,
                                            uint32_t count,bool allow_partials=false,TokenKind key=TokenKind::KW_STRUCT,
                                            bool fixed_extent=false,const Expr* extent_default=nullptr,
                                            bool completion=false,bool position=false,
                                            CallableRecord callable=CallableRecord::None,bool initialized=false,
                                            const TypeId* policy=nullptr) {
        if(!owner||owner->kind!=ScopeKind::Namespace||!t.parameters||t.parameters->parameters.size!=count||
           t.kind!=DeclKind::Template||!w||w->key!=key||w->final||w->has_base_clause||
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
           c->bases||c->base_count||c->dependent_bases||c->has_conversion_functions!=(position||callable==CallableRecord::Reference)||
           c->inherits_constructors||
           c->members_initialized!=bool(extent_default||position||initialized)||c->pack||c->packed||c->may_alias||c->alignment_request)return nullptr;
        if(fixed_extent) {
            if(count!=2||!sequence_parameters(t,h,owner,1,true,false,false,IndexKind::Storage,extent_default)||
               h->parameters[0]->owner!=f->definition_parameters||
               graph_.names.find(c->scope,h->parameters[0]->name)||graph_.names.find(c->scope,h->parameters[1]->name))
                return nullptr;
            return c;
        }
        for(uint32_t i=0;i<count;++i) {
            const auto* p=h->parameters[i];
            if(!t.parameters->parameters[i])return nullptr;
            auto parameter=*t.parameters->parameters[i];
            const auto* def=h->defaults?h->defaults[i]:nullptr;
            // The cursor checker binds this exact default to its policy
            // and its observed dependent specialization separately.
            if(i==1&&policy) {
                if(parameter.default_type!=policy||def!=policy||count!=2||!initialized)return nullptr;
                parameter.default_type=nullptr;
                def=nullptr;
            }
            if(!step(t.location)||!selector_type_head(&parameter,p,f->definition_parameters,i,
               callable==CallableRecord::VoidDefault,
               def,h->default_values?h->default_values[i]:nullptr)||
               (p->owner!=f->definition_parameters&&(!completion||count!=1||!forwards_.completion_parameter(c,p)))||
               graph_.names.find(c->scope,p->name))return nullptr;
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
                                     const Identifier* type,const Identifier* parameter,const Identifier* field=nullptr) {
        if(!e||e->kind!=ExprKind::Call||e->facts||e->adl_only)return nullptr;
        const auto& call=static_cast<const CallExpr&>(*e);
        const auto* callee=call.callee;
        if(!callee||callee->kind!=ExprKind::Id||callee->facts||callee->adl_only||call.arguments.size!=1)return nullptr;
        const auto* arg=call.arguments[0];
        if(field?!record_member_read(arg,parameter,field):
           (!arg||arg->kind!=ExprKind::Id||arg->facts||!unqualified_id(arg,parameter)))return nullptr;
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
// SPDX-License-Identifier: Apache-2.0
// A by-value guide and two converting constructors form dependent
// specializations while the primary is checked. These have no body,
// layout, definition or selected operation.
    struct ExtendedConstructor {
        enum Kind { DefaultMapped, MappedPack, CopyFrom, MoveFrom } kind;
        const ClassEntity* argument=nullptr;
        const Identifier* forward=nullptr;
        bool tag() const {return kind==DefaultMapped||kind==MappedPack;}
        unsigned arity() const {return !tag()?1u:kind==DefaultMapped?2u:3u;}
    };
    bool record_form_identity(const ClassEntity* c,const ClassEntity* form,bool guide,bool concrete=false) {
        const auto* facts=form?form->templ:nullptr;
        if(!facts||facts->role!=TemplateRole::Specialization||facts->pattern!=c||
           facts->dependent==concrete||facts->primary_arguments!=guide||facts->argument_count!=2||!facts->arguments||
           facts->explicit_specialization||facts->explicit_instantiation||facts->extern_instantiation||
           facts->alias_stand_in||facts->partial||facts->partials||facts->enclosing||facts->definition||
           facts->definition_state!=FactState::NotStarted||form->complete||form->scope||form->members||
           form->member_count||form->layout!=FactState::NotStarted||form->owner!=c->owner||form->name!=c->name||
           form->key!=c->key||!checked_type(form->type)||ClassOf(form->type)!=form||form->type->cv||
           !facts->binding||!facts->binding->hidden||facts->binding->entity!=form||
           !same_type(facts->binding->type,form->type))return false;
        return true;
    }
    bool record_formation(const ClassEntity* c,const Name* written,const ClassEntity* form,
                          const TemplateHead* h,bool guide,bool first) {
        const auto* facts=form?form->templ:nullptr;
        if(!written||written->global||written->typename_keyword||written->dependent_qualifier||
           written->components.size!=1||!record_form_identity(c,form,guide))return false;
        const auto& part=written->last();
        if(part.kind!=NameComponentKind::Identifier||part.identifier!=c->name||part.template_keyword||
           !part.has_arguments||part.expanded||part.arguments.size!=2||
           (first&&facts->specialization_location!=part.location))return false;
        for(unsigned i=0;i<2;++i) {
            const auto* p=h->parameters[i];
            if(!selector_written_type_arg(part.arguments[i],p->name)||!facts->arguments[i]||
               facts->arguments[i]!=p->type->canonical||!checked_type(facts->arguments[i]))return false;
        }
        return true;
    }
#include "sema/native_strict_extent_guide.inc"
    bool record_guide(const TemplateDecl& t,const Scope* owner) {
        if(inert_class_templates_.empty()||!owner||owner->kind!=ScopeKind::Namespace||
           (t.kind!=DeclKind::Template&&!TemplateConstraint(t))||
           !t.declaration||t.declaration->kind!=DeclKind::DeductionGuide||
           !t.parameters||t.parameters->parameters.size!=2||!step(t.location))return false;
        const auto& d=static_cast<const DeductionGuideDecl&>(*t.declaration);
        const auto* e=d.name?graph_.names.find(owner,d.name):nullptr;
        const auto* tag=e?e->tag:nullptr;
        if(!tag||tag!=e->type||!IsClassTemplate(tag)||e->value||tag->introduced_by_using||
           tag->declared_in!=owner||!tag->entity||tag->entity->kind!=EntityKind::Class||
           d.is_explicit||d.explicit_condition||!d.parameters||d.parameters->has_defaults||
           d.parameters->ellipsis||d.parameters->parameters.size!=2)return false;
        const auto* c=static_cast<const ClassEntity*>(tag->entity);
        if(TemplateConstraint(t))return extent_guide(t,owner,d,c);
        if(c->owner!=owner||!inert_class_templates_.contains(c)||c->templ->definition->members.size!=15)return false;
        const auto* f=NativeStrictTemplateAudit::declared_guide(analyzer_,c);
        const auto* h=f?HeadOf(f):nullptr;
        const ConstraintPredicate* constraint=nullptr;
        if(!h||!h->parameters||h->count!=2||h->trailing_pack!=2||h->argument_defaults||
           f->templ->deduction_guide!=DeductionGuideKind::Declared||!f->templ->trailing_result||
           !f->templated||f->member||f->defined||f->body||f->scope||f->owner!=owner||f->name!=d.name||
           f->is_explicit||f->default_arguments||f->parameters!=d.parameters||f->primary||PatternOf(f)||ArgumentsOf(f)||
           f->explicit_specialization||f->explicit_instantiation||f->extern_instantiation||f->instantiated||
           f->instantiation!=FactState::NotStarted||f->used||f->definition_demanded||f->demand_node||f->demands||
           !NativeStrictTemplateAudit::constraint(analyzer_,f,constraint)||constraint)return false;
        const auto* type=f->type;
        const auto* scope=h->parameters[0]?h->parameters[0]->owner:nullptr;
        if(!scope||scope->parent!=owner||graph_.names.find(scope,c->name)||!checked_type(type)||
           type->kind!=TypeKind::Function||type->param_count!=2||!type->params||type->variadic||
           type->cv||type->function_cv||!checked_type(type->element)||type->element->cv)return false;
        for(unsigned i=0;i<2;++i) {
            const auto* p=h->parameters[i];
            const auto* arg=d.parameters->parameters[i];
            if(!selector_type_head(t.parameters->parameters[i],p,scope,i,false,h->defaults?h->defaults[i]:nullptr,
                    h->default_values?h->default_values[i]:nullptr)||p->owner!=scope||
               !arg||arg->explicit_object||arg->default_argument||arg->specifiers.size!=1||arg->declarator||
               arg->specifiers[0].kind!=DeclSpecKind::Name||!expected_param_name(arg->specifiers[0].name,p->name)||
               !same_type(type->params[i],p->type))return false;
        }
        const auto* form=ClassOf(type->element);
        if(!record_formation(c,transform_name(d.result),form,h,true,true)||!record_formations_.emplace(form,0).second)
            return false;
        ++out_.lookup_identity_checks;
        return true;
    }
    static const Expr* record_negated(const Expr* e) {
        if(!e||e->facts||e->kind!=ExprKind::Unary)return nullptr;
        const auto& u=static_cast<const UnaryExpr&>(*e);
        return u.op==TokenKind::OP_LNOT&&!u.alternative?u.operand:nullptr;
    }
    static bool record_member_read(const Expr* e,const Identifier* parameter,const Identifier* field) {
        if(!e||e->kind!=ExprKind::Member||e->facts)return false;
        const auto& m=static_cast<const MemberExpr&>(*e);
        return m.op==TokenKind::OP_DOT&&expected_param_name(m.member,field)&&m.base&&
            m.base->kind==ExprKind::Id&&!m.base->facts&&unqualified_id(m.base,parameter);
    }
    bool record_visible(const ClassEntity* c,const Scope* scope,const Identifier* name,uint32_t loc) {
        if(!name)return false;
        for(auto* s=scope;s!=c->owner;s=s->parent)
            if(!s||!step(loc)||s->directives||graph_.names.find(s,name))return false;
        const auto* entry=graph_.names.find(c->owner,name);
        return entry&&entry->type&&!entry->type->introduced_by_using&&!entry->value;
    }
    bool record_predicate(const ClassEntity* c,const Scope* scope,const Expr* e,
                           const Identifier* type,const Identifier* other=nullptr) {
        const auto* operand=record_negated(e);
        if(!operand||operand->kind!=ExprKind::Id||operand->facts)return false;
        const auto* n=expected_id(operand);
        const auto* primary=expected_predicate(n,c->owner,other?2u:1u,type);
        if(!primary||!record_visible(c,scope,primary->name,e->location))return false;
        if(!other) {
            const auto it=reference_or_patterns_.find(primary);
            return it!=reference_or_patterns_.end()&&
                n->last().identifier==trivial_copy_value_member(it->second.bool_primary);
        }
        const auto it=same_type_patterns_.find(primary);
        return it!=same_type_patterns_.end()&&it->second.partial&&
            selector_written_type_arg(n->components[0].arguments[1],other)&&
            n->last().identifier==predicate_value_name(primary);
    }
    bool record_ref_trait(const Expr* e,GnuTrait kind,const Identifier* field,
                                 const Identifier* parameter,bool copy=false,bool pack=false) {
        if(!e||e->facts||e->kind!=ExprKind::BuiltinTrait)return false;
        const auto& tr=static_cast<const BuiltinTraitExpr&>(*e);
        const unsigned i=kind==GnuTrait::IsConvertible?0:1;
        if(tr.trait!=kind||tr.types.size!=2||tr.operand||
           !expected_param_name(transform_name(tr.types[1-i]),field))return false;
        const auto* x=tr.types[i];
        if(copy)return expected_written_ref(x,parameter,true);
        return x&&x->specifiers.size==1&&x->specifiers[0].kind==DeclSpecKind::Name&&
            expected_param_name(x->specifiers[0].name,parameter)&&record_rref(x->declarator,true,pack);
    }
    static bool record_rref(const Declarator* d,bool abstract,bool pack) {
        if(!pack)return cast_reference_declarator(d,TokenKind::OP_LAND,abstract,false);
        if(!d||d->pack!=PackPosition::BeforeName)return false;
        Declarator plain=*d;
        plain.pack=PackPosition::None;
        return cast_reference_declarator(&plain,TokenKind::OP_LAND,abstract,false);
    }
// SPDX-License-Identifier: Apache-2.0
// Extend the two-field record only as a single checked declaration shape.
// Validate overloads, tag identities, argument order and the complete
// deferred constraint/body syntax. No operation on an element is proved.
    bool extended_head(const ClassEntity* c,const TemplateDecl* td,const FunctionEntity* f,
                       const ExtendedConstructor& special) {
        const auto* h=HeadOf(f);
        const auto* scope=f->template_parameters;
        const bool pack=special.kind==ExtendedConstructor::MappedPack;
        const unsigned count=special.kind==ExtendedConstructor::DefaultMapped?1u:2u;
        if(!td||td->kind!=DeclKind::Template||TemplateConstraint(*td)||!td->parameters||
           td->parameters->parameters.size!=count||!h||h->count!=count||!h->parameters||
           h->trailing_pack!=(pack?1u:count)||h->argument_defaults||!scope||scope->parent!=c->scope||
           !f->templated||f->templ->trailing_result||f->templ->definition_type||
           graph_.names.find(scope,c->name))return false;
        for(unsigned i=0;i<2;++i) {
            if(graph_.names.find(scope,c->templ->head->parameters[i]->name))return false;
            if(i>=count)continue;
            const auto* p=h->parameters[i];
            const auto* wp=td->parameters->parameters[i];
            if(!p||p->owner!=scope||!wp||(h->defaults&&h->defaults[i])||(h->default_values&&h->default_values[i]))
                return false;
            if(i!=1||!pack) {
                if(!selector_type_head(wp,p,scope,i,false,nullptr,nullptr))return false;
                continue;
            }
            const auto* entry=p->name?graph_.names.find(scope,p->name):nullptr;
            const auto* b=entry?entry->type:nullptr;
            const auto* primary=p->canonical;
            if(wp->kind!=TemplateParameterKind::Type||!wp->pack||wp->name!=p->name||wp->default_type||wp->default_value||
               p->non_type||p->template_template||!p->pack||p->index!=i||p->value_type||
               !checked_type(p->type)||p->type->kind!=TypeKind::TemplateParameter||p->type->cv||
               !primary||primary->canonical!=primary||!primary->pack||primary->depth!=p->depth||primary->index!=i||
               !same_type(p->type,primary->type)||!b||b->entity!=p||b->declared_in!=scope||!same_type(b->type,p->type))
                return false;
        }
        return true;
    }
    bool extended_guard(const ClassEntity* c,const TemplateHead* h,const ConstraintPredicate& pred,
                        const Expr* condition,const ExtendedConstructor& special) {
        const bool pack=special.kind==ExtendedConstructor::MappedPack;
        const bool copy=special.kind==ExtendedConstructor::CopyFrom;
        const Expr* terms[5]={bare(pred.trailing)};
        const unsigned count=!special.tag()?5u:pack?4u:3u;
        for(unsigned i=count-1;i;--i) {
            const auto* op=expected_binary(terms[0],TokenKind::OP_LAND);
            if(!op||op->facts||!op->left||!op->right||!step(op->location))return false;
            terms[i]=op->right;terms[0]=op->left;
        }
        if(special.tag()) {
            const auto* first=c->templ->head->parameters[0]->name;
            const auto* second=c->templ->head->parameters[1]->name;
            const auto* a=h->parameters[0]->name;
            if(condition||!record_trait(record_negated(terms[count-1]),GnuTrait::ReferenceConstructsFromTemporary,first,a))
                return false;
            if(!pack)return record_trait(terms[0],GnuTrait::IsConstructible,first,a)&&
                record_trait(terms[1],GnuTrait::IsConstructible,second);
            const auto* n=expected_binary(terms[0],TokenKind::OP_GT);
            const auto* args=h->parameters[1]->name;
            return n&&!n->facts&&n->left&&n->left->kind==ExprKind::SizeofPack&&!n->left->facts&&
                static_cast<const SizeofPackExpr*>(n->left)->pack==args&&expected_literal(n->right,"1")&&
                record_ref_trait(terms[1],GnuTrait::IsConstructible,first,a)&&
                record_ref_trait(terms[2],GnuTrait::IsConstructible,second,args,false,true);
        }
        const auto* either=expected_binary(condition,TokenKind::OP_LOR);
        const auto* distinct=expected_binary(terms[0],TokenKind::OP_LOR);
        if(!either||either->facts||!distinct||distinct->facts)return false;
        for(unsigned i=0;i<2;++i) {
            const auto* field=c->templ->head->parameters[i]->name;
            const auto* argument=h->parameters[i]->name;
            if(!record_predicate(c,pred.prototype,i?distinct->right:distinct->left,argument,field)||
               !record_predicate(c,pred.prototype,terms[i+1],field)||
               !record_ref_trait(terms[i+3],GnuTrait::IsConstructible,field,argument,copy)||
               !record_ref_trait(record_negated(i?either->right:either->left),
                                 GnuTrait::IsConvertible,field,argument,copy))return false;
        }
        return true;
    }
    const ClassEntity* record_tag(const ClassEntity* c,const Scope* scope,const ParameterDeclaration* p,const Type* type) {
        if(!p||p->default_argument||p->explicit_object||p->specifiers.size!=1||p->declarator||
           p->specifiers[0].kind!=DeclSpecKind::Name||!checked_type(type)||type->cv)return nullptr;
        const auto* n=p->specifiers[0].name;
        const auto* tag=ClassOf(type);
        const auto it=type_tags_.find(tag);
        if(!tag||it==type_tags_.end()||it->second||!tag->owner||tag->owner->kind!=ScopeKind::Namespace||
           tag->owner->parent!=c->owner||!n||n->global||n->typename_keyword||n->dependent_qualifier||
           n->components.size!=2||!same_type(type,tag->type))return nullptr;
        for(const auto& id:n->components)
            if(id.kind!=NameComponentKind::Identifier||id.template_keyword||id.has_arguments)return nullptr;
        const auto* ns=n->components[0].identifier;
        if(n->last().identifier!=tag->name||!record_visible(c,scope,ns,p->location))return nullptr;
        const auto* b=graph_.names.find(c->owner,ns)->type;
        return b->kind==BindingKind::Namespace&&b->entity==tag->owner->entity&&b->declared_in==c->owner?tag:nullptr;
    }
    // Analyzer::define_function and its prototype keep unnamed parameters
    // in the binding list but never insert them into name lookup.
    bool unnamed_tag(const Binding* b,const Scope* owner,const Type* tag) {
        return b&&b->kind==BindingKind::Parameter&&!b->name&&b->entity&&b->entity->kind==EntityKind::Parameter&&
            b->entity->owner==owner&&!b->entity->name&&!b->declared_in&&!b->dependent&&
            same_type(b->type,tag)&&same_type(b->entity->type,tag);
    }
    bool extended_constructor(const ClassEntity* c,const FunctionEntity* f,const ConstraintPredicate& pred,
                              const Expr* condition,const CtorInitializer& init,ExtendedConstructor& special) {
        const auto* h=HeadOf(f);
        if(!extended_guard(c,h,pred,condition,special))return false;
        const bool copy=special.kind==ExtendedConstructor::CopyFrom;
        const auto& params=f->parameters->parameters;
        const auto* types=f->type->params;
        auto* actual=f->scope->bindings;
        auto* prototype=pred.prototype->bindings;
        if(special.tag()) {
            special.argument=record_tag(c,pred.prototype,params[0],types[0]);
            if(!special.argument||!unnamed_tag(actual,f->scope,types[0])||
               !unnamed_tag(prototype,pred.prototype,types[0]))return false;
            actual=actual->next;prototype=prototype->next;
        }
        for(unsigned i=0;i<2;++i) {
            const auto& member=init.initializers[i];
            const auto* field=(i?c->last_member:c->members)->variable->name;
            const bool empty=i&&special.kind==ExtendedConstructor::DefaultMapped;
            if(!expected_param_name(member.name,field)||member.braced||member.pack||member.list||
               member.arguments.size!=(empty?0u:1u))return false;
            if(empty)continue;
            const auto* p=h->parameters[i];
            const unsigned j=special.tag()?i+1:0;
            const auto* arg=params[j];
            const auto* ty=types[j];
            const bool pack=i&&special.kind==ExtendedConstructor::MappedPack;
            if(!arg||arg->default_argument||arg->explicit_object||arg->specifiers.size!=(copy?2u:1u)||
               arg->specifiers[copy?1:0].kind!=DeclSpecKind::Name||!checked_type(ty)||
               ((!i||special.tag())&&!record_parameter(c,h,arg,ty,special,pack)))return false;
            const auto* id=arg->declarator->name->last().identifier;
            if(!i||special.tag()) {
                if(!exchange_parameter(f->scope,actual,id,ty)||!actual->dependent||
                   !exchange_parameter(pred.prototype,prototype,id,ty))return false;
                actual=actual->next;prototype=prototype->next;
            }
            const auto* e=member.arguments[0];
            if(copy) {
                if(!record_member_read(e,id,field))return false;
                continue;
            }
            if(pack) {
                if(!e||e->facts||e->kind!=ExprKind::PackExpansion)return false;
                e=static_cast<const PackExpansionExpr*>(e)->pattern;
            }
            const auto* helper=record_forward(e,c->owner,f->scope,p->name,id,special.tag()?nullptr:field);
            if(!helper||(special.forward&&helper!=special.forward))return false;
            special.forward=helper;
        }
        return !actual&&!prototype;
    }
    bool record_parameter(const ClassEntity* c,const TemplateHead* h,const ParameterDeclaration* arg,
                          const Type* ty,ExtendedConstructor& special,bool pack) {
        const bool copy=special.kind==ExtendedConstructor::CopyFrom;
        const auto* name=arg->specifiers[copy?1:0].name;
        if(pack) {
            if(ty->kind!=TypeKind::Expansion||!checked_type(ty->element))return false;
            ty=ty->element;
        }
        if(ty->cv||!checked_type(ty->element))return false;
        if(copy) {
            if(arg->specifiers[0].kind!=DeclSpecKind::Keyword||arg->specifiers[0].keyword!=TokenKind::KW_CONST||
               !cast_reference_declarator(arg->declarator,TokenKind::OP_AMP,false,false)||
               ty->kind!=TypeKind::LValueReference||ty->element->cv!=kConst)return false;
        }else if(!record_rref(arg->declarator,false,pack)||ty->kind!=TypeKind::RValueReference||ty->element->cv)
            return false;
        if(special.tag()) {
            const auto* p=h->parameters[pack?1:0];
            return expected_param_name(name,p->name)&&same_type(ty->element,p->type);
        }
        special.argument=ClassOf(ty->element);
        return record_formation(c,name,special.argument,h,false,copy);
    }
    bool extended_record(const ClassEntity* c,const ClassSpecifier* w) {
        const auto& m=w->members;
        const auto& first=static_cast<const SpecialMemberDecl&>(*m[4]);
        if(!record_constructor(c,first,nullptr))return false;
        const auto* either=expected_binary(first.specifiers[1].operand,TokenKind::OP_LOR);
        const auto* probe=either?record_default_operand(either->left,c,c->templ->head->parameters[0]->name):nullptr;
        if(!probe)return false;
        ExtendedConstructor extra[]={{ExtendedConstructor::DefaultMapped},{ExtendedConstructor::MappedPack},
                                     {ExtendedConstructor::CopyFrom},{ExtendedConstructor::MoveFrom}};
        const Identifier* forward=nullptr;
        const Binding* declarations[6]={first.declared};
        for(unsigned i=1;i<6;++i) {
            if(m[4+i]->kind!=DeclKind::Template)return false;
            const auto& td=static_cast<const TemplateDecl&>(*m[4+i]);
            if(!td.declaration||td.declaration->kind!=DeclKind::SpecialMember)return false;
            const auto& d=static_cast<const SpecialMemberDecl&>(*td.declaration);
            auto* mode=i==3?nullptr:&extra[i<3?i-1:i-2];
            if(!record_constructor(c,d,&td,mode,i==3?&forward:nullptr)||
               d.declared->name!=first.declared->name)return false;
            declarations[i]=d.declared;
        }
        if(!forward||extra[0].forward!=forward||extra[0].argument==extra[1].argument||extra[0].argument->owner!=probe->owner||
           extra[1].argument->owner!=probe->owner||extra[2].argument!=extra[3].argument||
           extra[0].forward!=extra[1].forward||extra[0].forward!=extra[3].forward)return false;
        const auto* entry=graph_.names.find(c->scope,first.declared->name);
        unsigned mask=0;
        for(const auto* node=entry?entry->functions:nullptr;node;node=node->next) {
            if(!step(w->location))return false;
            unsigned bit=0;
            for(unsigned i=0;i<6;++i)if(node->binding==declarations[i])bit|=1u<<i;
            if(!bit||(mask&bit))return false;
            mask|=bit;
        }
        if(mask!=63||!record_comparison(m[10],c,TokenKind::OP_EQ)||
           !record_comparison(m[11],c,TokenKind::OP_LT,true)||!record_comparison(m[12],c,TokenKind::OP_GT,true)||
           !record_comparison(m[13],c,TokenKind::OP_LE,true)||!record_comparison(m[14],c,TokenKind::OP_GE,true)||
           !inert_class_templates_.insert(c).second||!record_formations_.emplace(extra[2].argument,1).second)return false;
        ++out_.lookup_identity_checks;
        return true;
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
    bool record_constructor(const ClassEntity* c,const SpecialMemberDecl& d,const TemplateDecl* td,
                            ExtendedConstructor* special=nullptr,const Identifier** forward=nullptr) {
        const auto* b=d.declared;
        const auto* f=function(b);
        const auto* fn=d.declarator;
        const bool tag=special&&special->tag();
        if(!inert_record_member(c,b,f,d.location,tag)||!f->constructor||
           !(special?extended_head(c,td,f,*special):record_constructor_head(td,c,f)))return false;
        const auto* t=f->type;
        if(!same_type(t,f->signature)||t->kind!=TypeKind::Function||t->cv||t->function_cv||t->variadic||
           t->target!=target_model::Target::Linux||!scalar(t->element,true)||!IsVoid(t->element)||
           t->param_count!=(special?special->arity():td?2u:0u)||(td&&!t->params)||d.attributes||!d.definition||d.initializer||
           d.specifiers.size!=2||d.specifiers[0].kind!=DeclSpecKind::Keyword||d.specifiers[0].keyword!=TokenKind::KW_CONSTEXPR||
           d.specifiers[1].kind!=DeclSpecKind::Keyword||d.specifiers[1].keyword!=TokenKind::KW_EXPLICIT||
           !fn||fn->attributes||fn->abstract||fn->nested||fn->pack!=PackPosition::None||!fn->pointers.empty()||
           fn->suffixes.size!=1||fn->name!=d.name||!expected_param_name(d.name,c->name))return false;
        const auto* condition=d.specifiers[1].operand;
        const auto& suffix=fn->suffixes[0];
        const auto* params=f->parameters;
        const auto* guard=RequiresClause(&suffix);
        if(bool(condition)==tag||!guard||suffix.qualifiers.size!=1||suffix.parameters!=params||
           !params||params->has_defaults||params->ellipsis||params->parameters.size!=t->param_count)return false;
        const auto* parent=td?f->template_parameters:c->scope;
        const ConstraintPredicate* pred=nullptr;
        if(tag) {
            if(!NativeStrictTemplateAudit::constraint(analyzer_,f,pred))return false;
        }else pred=NativeStrictTemplateAudit::constructor(analyzer_,f,condition,parent);
        const auto* proto=pred?pred->prototype:nullptr;
        if(!pred||pred->kind!=EntityKind::ConstraintPredicate||pred->head!=HeadOf(f)||
           pred->owner!=c->scope||pred->parameters!=f->template_parameters||pred->definition||
           pred->trailing!=guard||pred->location!=guard->location||pred->type_constraint_count||
           pred->normalization_state!=FactState::NotStarted||pred->normalized||
           !scalar(pred->type)||pred->type->fundamental!=FundamentalType::Bool||!checked_type(pred->type)||
           !checked_type(pred->this_type)||pred->this_type->kind!=TypeKind::Pointer||
           !same_type(pred->this_type->element,c->type)||!proto||proto->kind!=ScopeKind::Function||
           proto->parent!=parent||proto->entity||proto==f->scope||
           (!special&&!record_conditions(c,HeadOf(f),condition,guard)))return false;
        const auto* scope=f->scope;
        const auto* block=scope?scope->children:nullptr;
        const auto& body=d.body;
        if(!scope||scope->kind!=ScopeKind::Function||scope->entity!=f||scope->parent!=parent||
           !block||block->kind!=ScopeKind::Block||block->parent!=scope||block->next_sibling||
           block->bindings||block->children||f->body!=&body||body.try_block||body.reserved_call||
           !body.body||!body.body->items.empty()||body.body->function_body_syntax||
           !body.ctor_initializer||body.ctor_initializer->initializers.size!=2)return false;
        if(special)return extended_constructor(c,f,*pred,condition,*body.ctor_initializer,*special);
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
        if(forward)*forward=helper;
        return !actual&&!prototype;
    }
#include "sema/native_strict_extent_record.inc"
    bool inert_template_record(const TemplateDecl& t,const Scope* owner) {
        if(summaries_||unexpected_enrolled_||expected_provider_witness_||allocation_role_||analyzer_.c_source()||
           !t.declaration||t.declaration->kind!=DeclKind::Class)return false;
        const auto& d=static_cast<const ClassDecl&>(*t.declaration);
        const auto* w=d.specifier.kind==DeclSpecKind::Class?d.specifier.class_specifier:nullptr;
        if(w&&!fixed_storages_.empty()&&fixed_extent_record(t,owner,*w))return true;
        if(!w||(w->members.size!=6&&w->members.size!=8&&w->members.size!=15))return false;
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
        if(m.size==15)return extended_record(c,w);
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
