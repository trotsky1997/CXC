// SPDX-License-Identifier: Apache-2.0
// One uninstantiated, raw single-owner declaration family. Validate the
// dependent operations but never select a deleter, form a specialization,
// evaluate a constraint, issue a new/delete proof or permit an owner value.
    struct UniqueDeclarations {
        enum Stage : unsigned {
            Callback, VoidCallback, IntCallback, VoidSafe, IntSafe,
            Requirement, Exchange, Array, Unbounded, Bounded, Raw, RawPartial,
            Address, DeletedAddress, Traits, TraitPointer, Identity,
            Delete, Owner, Swap, LeftEqual, RightEqual, LeftUnequal, RightUnequal,
            Factory, Complete
        } next=Callback;
        const Scope* detail=nullptr;
        const ClassEntity *callback=nullptr,*array=nullptr,*guard=nullptr,*raw=nullptr,
                          *traits=nullptr,*dispose=nullptr,*owner=nullptr;
        const ConceptEntity* condition=nullptr;
        const FunctionEntity *exchange=nullptr,*address=nullptr;
        const Identifier *adl=nullptr,*pointer=nullptr,*deleter=nullptr,*member=nullptr;
        const FunctionEntity* op[22]{};
        // A use that supplies fewer arguments than the full key fills
        // both rows of the actual cache. Keep both keys and one entity.
        struct Formation {unsigned arity;unsigned short_count;unsigned observed=0;};
        std::unordered_map<const ClassEntity*,Formation> forms;
        std::unordered_set<const Entity*> members;
        std::unordered_set<const FunctionEntity*> functions;
    } up_;
    using UP=UniqueDeclarations;
    bool quiet_method(const FunctionEntity* f) {
        return alloc_quiet(f)&&!f->implicit&&!f->instantiated&&!f->primary&&!PatternOf(f)&&!ArgumentsOf(f)&&
            f->instantiation==FactState::NotStarted;
    }
    bool up_register(const FunctionEntity* f) {
        return quiet_method(f)&&up_.members.insert(f).second&&up_.functions.insert(f).second;
    }
    bool up_form(const ClassEntity* c,const ClassEntity* family,const Type* first,const Type* second,
                 unsigned loc,unsigned repeats,unsigned shortened=0,bool shared=false) {
        const auto* f=c?c->templ:nullptr;
        const unsigned count=family==up_.raw?3:second?2:1;
        if(!family||!f||f->role!=TemplateRole::Specialization||f->pattern!=family||f->partial||
           f->argument_count!=count||!f->arguments||!first||f->arguments[0]!=first->canonical||
           (second&&f->arguments[1]!=second->canonical)||(count==3&&(!f->arguments[2]||!IsVoid(f->arguments[2])))||
           !f->dependent||!c->type||ClassOf(c->type)!=c||f->specialization_location!=loc||f->dependent_repeats!=repeats||
           f->definition_state!=FactState::NotStarted||f->definition||f->definition_parameters||f->alias_stand_in||
           f->explicit_specialization||f->explicit_instantiation||f->extern_instantiation||
           c->owner!=family->owner||c->name!=family->name||!checked_type(c->type)||c->type->cv||
           c->complete||c->scope||c->bases||c->members||c->member_count||c->layout!=FactState::NotStarted||
           NativeStrictTemplateAudit::existing_family(analyzer_,family,f->arguments,count)!=c||
           (shortened&&NativeStrictTemplateAudit::existing_family(analyzer_,family,f->arguments,shortened)!=c))return false;
        if(shared)return sh_.forms.emplace(c,false).second;
        return up_.forms.emplace(c,UP::Formation{count,shortened}).second;
    }
    bool up_head(const TemplateDecl& t,const TemplateHead* h,const Scope* home,unsigned count,
                 const TypeId* fallback=nullptr,bool constrained=false) {
        if(!h||!h->parameters||h->count!=count||!t.parameters||t.parameters->parameters.size!=count||
           h->trailing_pack!=count||h->argument_defaults||!count||!h->parameters[0])return false;
        const auto* params=h->parameters[0]->owner;
        if(!params||params->parent!=home||params->kind!=ScopeKind::TemplateParameters||params->directives||
           (!constrained&&(TemplateConstraint(t)||!NativeStrictTemplateAudit::unconstrained(analyzer_,h))))return false;
        for(unsigned i=0;i<count;++i) {
            const auto* w=t.parameters->parameters[i];const auto* p=h->parameters[i];
            const auto* d=i+1==count?fallback:nullptr;
            if(!w||!p||w->kind!=TemplateParameterKind::Type||w->pack||p->pack||w->name!=p->name||
               p->index!=i||p->owner!=params||!p->canonical||p->non_type||p->template_template||
               !checked_type(p->type)||p->type->kind!=TypeKind::TemplateParameter||
               (!p->name&&(!d||!selector_void_default(d)))||w->default_type!=d||w->default_value||
               (h->defaults?h->defaults[i]:nullptr)!=d||(h->default_values&&h->default_values[i]))return false;
        }
        return true;
    }
    const ClassEntity* up_class(const TemplateDecl& t,const ClassSpecifier* w,const Scope* owner,
                                unsigned arity,unsigned members,const ClassEntity* primary=nullptr,
                                const TypeId* fallback=nullptr) {
        if(!w||!w->name||w->members.size!=members||w->key!=(members==34?TokenKind::KW_CLASS:TokenKind::KW_STRUCT)||
           w->attributes||w->final||w->pack||w->storage||w->name->global||w->name->components.size!=1||
           w->name->last().template_keyword||w->name->last().has_arguments!=bool(primary))return nullptr;
        const auto* c=selector_definition(w,t.location);
        const auto* f=c?c->templ:nullptr;
        if(!f||f->definition!=w||f->pattern!=primary||f->role!=(primary?TemplateRole::Partial:TemplateRole::Template)||
           f->alias_stand_in||f->explicit_instantiation||f->extern_instantiation||f->explicit_specialization||
           !c->complete||c->owner!=owner||!c->scope||c->scope->entity!=c||c->scope->directives||
           c->scope->parent!=f->definition_parameters||!up_head(t,f->head,owner,arity,fallback)||
           f->head->parameters[0]->owner!=f->definition_parameters||c->name!=w->name->last().identifier||
           c->key!=w->key||c->anonymous||c->dynamic||c->polymorphic||c->inherits_constructors||
           c->members_initialized||c->pack||c->packed||c->may_alias||c->alignment_request||
           c->layout!=FactState::NotStarted||!checked_type(c->type)||ClassOf(c->type)!=c||c->type->cv||
           alloc_tag(owner,c->name)!=(primary?primary:c)||!up_.members.insert(c).second)return nullptr;
        return c;
    }
    bool up_bool_base(const ClassEntity* c,bool yes) {
        const auto* base=same_type_base(c,yes);
        if(!base||c->members||c->member_count||c->dependent_bases||!c->empty)return false;
        const auto& w=c->templ->definition->bases;
        if(w.size!=1||w[0].has_access||w[0].is_virtual||w[0].dependent||w[0].pack||
           !plain_name(w[0].name)||w[0].name->qualified())return false;
        const auto* id=w[0].name->last().identifier;
        if(graph_.names.find(c->owner,id))return false;
        const auto* a=graph_.names.find(allocator_rt(),id);
        const auto* b=a?a->type:nullptr;
        return b&&b->declared_in==allocator_rt()&&!b->introduced_by_using&&b->kind==BindingKind::TypeAlias&&
            b->entity&&b->entity->kind==EntityKind::Typedef&&same_type(b->type,b->entity->type)&&same_type(b->type,base->type);
    }
    bool up_callback(const TemplateDecl& t,const Scope* owner) {
        if(owner!=up_.detail)return false;
        const auto* w=alloc_spec(t);
        const auto* c=up_class(t,w,owner,1,0,up_.callback);
        if(!c||!up_bool_base(c,true)||!invoke_component(w->name->last(),2))return false;
        const auto* h=c->templ;
        const auto* p=h->head->parameters[0];
        const auto* sig=h->argument_count==2&&h->arguments?alloc_pointee(h->arguments[0]):nullptr;
        const bool safe=up_.next>=UP::VoidSafe;
        const bool integer=up_.next==UP::IntCallback||up_.next==UP::IntSafe;
        if(!sig||sig->kind!=TypeKind::Function||!checked_type(sig)||sig->param_count!=1||!sig->params||
           sig->function_cv||sig->variadic||sig->ref!=RefQualifier::None||!sig->element||sig->element->cv||
           sig->element->kind!=TypeKind::Fundamental||bool(sig->owner)!=safe||
           (safe&&(sig->owner->kind!=TypeKind::Value||sig->owner->bound!=1||!opt_bool(sig->owner->element)))||
           !same_type(alloc_pointee(sig->params[0]),p->type)||!same_type(h->arguments[1],p->type)||
           !selector_written_type_arg(w->name->last().arguments[1],p->name))return false;
        return integer?sig->element->fundamental==FundamentalType::Int:IsVoid(sig->element);
    }
    // requires (D& a, D& b) { { swap(a,b) } noexcept; }.
    // Inspect the import set, not the outcome of future ADL.
    bool up_concept(const TemplateDecl& t,const Scope* ns) {
        if(ns!=up_.detail||t.declaration->kind!=DeclKind::Concept)return false;
        const auto& d=static_cast<const ConceptDecl&>(*t.declaration);
        const auto* c=local_concept(ns,d.name);
        const auto* e=d.constraint;
        if(!c||c->definition!=e||c->location!=d.location||!up_head(t,c->head,ns,1)||
           !e||e->kind!=ExprKind::Requires||!e->facts||e->facts->flags!=kValueDependentUse||
           e->facts->entity||e->facts->conversion||e->facts->category!=ValueCategory::PRValue)return false;
        const auto& r=static_cast<const RequiresExpr&>(*e);
        if(!r.parameters||r.parameters->parameters.size!=2||r.parameters->ellipsis||r.parameters->has_defaults||
           r.pattern_parameters||!r.parameter_packs.empty()||r.requirements.size!=1)return false;
        const auto& q=r.requirements[0];
        const auto* call=alloc_call(q.expression,2);
        const auto* name=call?expected_id(call->callee):nullptr;
        if(q.kind!=RequirementKind::Compound||!q.is_noexcept||q.type||q.return_constraint||
           !plain_name(name)||name->qualified())return false;
        const auto* p=c->head->parameters[0];
        for(unsigned i=0;i<2;++i) {
            const auto* arg=r.parameters->parameters[i];
            if(!arg||arg->specifiers.size!=1||arg->specifiers[0].kind!=DeclSpecKind::Name||
               !expected_param_name(arg->specifiers[0].name,p->name)||arg->default_argument||arg->explicit_object||
               !cast_reference_declarator(arg->declarator,TokenKind::OP_AMP,false,false)||
               !opt_id(call->arguments[i],arg->declarator->name->last().identifier))return false;
        }
        const auto* entry=graph_.names.find(ns,name->last().identifier);
        if(!entry||entry->type||entry->tag||!entry->functions||entry->value!=entry->functions->binding)return false;
        // using-declarations import overloads visible at this point. The
        // additional candidates are independently checked, earlier
        // handle and string exchanges. Later overloads are invisible.
        const auto* earlier=exc_.fn[EH::Swap];
        const bool handle=earlier&&earlier->owner==alloc_.api&&earlier->name==name->last().identifier;
        const auto* swap=string_operators_.roots[StringOperators::Swap];
        const bool text=swap&&swap->owner==alloc_.api&&swap->name==name->last().identifier;
        unsigned roles=0;
        for(auto* x=entry->functions;x;x=x->next) {
            const auto* b=x->binding;
            const auto* f=function(b);
            const auto it=inert_functions_.find(f);
            if(!step(d.location)||!b||!f||!b->introduced_by_using||b->declared_in!=ns||b->hidden||b->invisible||
               f->name!=name->last().identifier||b->name!=f->name)return false;
            if(handle&&f==earlier) {
                if(roles&16)return false;
                roles|=16;
                continue;
            }
            if(text&&f==swap) {
                if(roles&32)return false;
                roles|=32;
                continue;
            }
            if(it==inert_functions_.end()||!it->second.exchange())return false;
            auto role=it->second.role;
            unsigned bit=role==InertRole::PointerExchange?1u:role==InertRole::MoveExchange?2u:
                         role==InertRole::EnumExchange?4u:role==InertRole::UnionExchange?8u:0u;
            if(!bit||(roles&bit)||f->owner!=(bit<4?alloc_.api:allocator_rt()))return false;
            roles|=bit;
        }
        if(roles!=((handle?31u:15u)|(text?32u:0u)))return false;
        up_.adl=name->last().identifier;
        up_.condition=c;
        return up_.members.insert(c).second;
    }
    bool up_exchange(const TemplateDecl& t,const Scope* ns) {
        const auto* f=alloc_function(&t,ns,1,2,false,true);
        if(ns!=up_.detail||!f||!IsVoid(f->type->element)||f->body->body->items.size!=1)return false;
        const auto* call=alloc_call(slot_expression(f->body->body->items[0]),2);
        if(!call||!opt_id(call->callee,up_.adl))return false;
        const auto* p=f->scope->bindings;
        for(unsigned i=0;i<2;++i,p=p->next)
            if(!p||!p->name||p->name==up_.adl||!opt_id(call->arguments[i],p->name)||
               !same_type(alloc_pointee(p->type,true),HeadOf(f)->parameters[0]->type))return false;
        up_.exchange=f;
        return up_register(f);
    }
    bool up_array(const TemplateDecl& t,const Scope* ns) {
        const auto* w=alloc_spec(t);
        const auto* c=ns==up_.detail&&w?selector_definition(w,t.location):nullptr;
        if(!c||!c->templ||(up_.array?c->templ->pattern!=up_.array:!array_family(c))||
           !type_only_unary_predicate(t)||!up_.members.insert(c).second)return false;
        if(!up_.array)up_.array=c;
        const auto i=array_declarations_.find(up_.array);
        if(i==array_declarations_.end())return false;
        return up_.next==UP::Array?up_.array==c:(up_.next==UP::Unbounded?i->second.unbounded:i->second.bounded)==c;
    }
    static const Identifier* up_nested(const TemplateArgument& a,const Identifier* owner) {
        const auto* n=invocation_name(a.type);
        if(a.expression||a.pack||!n||n->global||!n->typename_keyword||n->dependent_qualifier||
           n->components.size!=2||!invoke_component(n->components[0],0)||!invoke_component(n->last(),0)||
           n->components[0].identifier!=owner)return nullptr;
        return n->last().identifier;
    }
    // Observe the discarded alias argument and bind the same dependent
    // member name in the base. Its lookup at instantiation is not proved.
    bool up_raw(const TemplateDecl& t,const Scope* ns,bool partial) {
        const auto* w=alloc_spec(t);
        const auto* fallback=t.parameters->parameters.size==3?t.parameters->parameters[2]->default_type:nullptr;
        if(ns!=up_.detail||!w||w->bases.size!=1||(!partial&&!selector_void_default(fallback)))return false;
        const auto* c=up_class(t,w,ns,partial?2:3,0,up_.raw,fallback);
        if(!c)return false;
        const auto* f=c->templ;
        if(!partial) {
            if(f->head->parameters[2]->name||!up_bool_base(c,true)||!f->partials||!f->partials->templ||
               f->partials->templ->next_partial)return false;
            up_.raw=c;return true;
        }
        const auto& row=w->name->last();
        const auto* p=f->head->parameters;
        if(up_.raw->templ->partials!=c||f->argument_count!=3||!f->arguments||!invoke_component(row,3)||
           !invoke_argument(row.arguments[0],f->arguments[0],p[0])||!invoke_argument(row.arguments[1],f->arguments[1],p[1])||
           !c->dependent_bases||!c->empty||c->bases||c->members||!invoke_base(w->bases[0],true))return false;
        const auto& a=row.arguments[2];
        const auto* n=invocation_name(a.type);
        if(!n||n->global||n->typename_keyword||n->components.size!=1||a.pack||a.expression||
           !invoke_component(n->last(),1))return false;
        const auto* id=up_nested(n->last().arguments[0],p[0]->name);
        const auto* entry=graph_.names.find(allocator_rt(),n->last().identifier);
        const auto* b=entry?entry->type:nullptr;
        const auto* alias=b&&b->entity&&b->entity->kind==EntityKind::AliasTemplate?
            static_cast<const AliasTemplateEntity*>(b->entity):nullptr;
        const auto* selection=invocation_instance(f->arguments[2],1);
        if(!id||!alias||!checked_void_packs_.contains(alias)||!selection||alias->stand_in!=selection->templ->pattern||
           graph_.names.find(ns,n->last().identifier)||selection->templ->dependent_repeats||
           selection->templ->specialization_location!=n->location)return false;
        const auto* pack=selection->templ->arguments[0];
        const auto* base=w->bases[0].name;
        if(!pack||pack->kind!=TypeKind::Pack||pack->param_count!=1||!pack->params||
           !pack->params[0]||pack->params[0]->kind!=TypeKind::TemplateParameter||
           !base||base->components.size!=1||!invoke_component(base->last(),2)||
           up_nested(base->last().arguments[0],p[0]->name)!=id||graph_.names.find(ns,base->last().identifier))return false;
        const auto* same=alloc_tag(allocator_rt(),base->last().identifier);
        const auto& ptr=base->last().arguments[1];
        if(!same||!same_type_patterns_.contains(same)||!same_type_patterns_.at(same).partial||
           ptr.pack||ptr.expression||!ptr.type||ptr.type->specifiers.size!=1||
           ptr.type->specifiers[0].kind!=DeclSpecKind::Name||
           !expected_param_name(ptr.type->specifiers[0].name,p[1]->name)||
           !cast_reference_declarator(ptr.type->declarator,TokenKind::OP_STAR,true,false))return false;
        up_.member=id;
        return true;
    }
    // Require exact bindings, declarators, parameter identities and quiet
    // template state even for the deleted overloads. No body is executed.
    struct SharedMethodMode {Access access;bool pack,hidden;};
    const FunctionEntity* up_method(const Decl* item,const Scope* owner,unsigned nargs,
                                    unsigned templates=0,bool ce=false,bool nt=true,
                                    bool deleted=false,bool defaulted=false,bool grouped=false,
                                    bool reset=false,bool stat=false,bool unique=true,
                                    const SharedMethodMode* shared=nullptr) {
        const bool hidden=shared&&shared->hidden;
        const auto access=shared?shared->access:Access::Public;
        if(!item||!step(item->location))return nullptr;
        const auto* t=item->kind==DeclKind::Template||item->kind==DeclKind::ConstrainedTemplate?
            static_cast<const TemplateDecl*>(item):nullptr;
        if(t)item=t->declaration;
        if(!item||bool(t)!=bool(templates))return nullptr;
        const Binding* b=nullptr;
        const Declarator* w=nullptr;
        const Initializer* init=nullptr;
        const FunctionBody* body=nullptr;
        if(item->kind==DeclKind::Function) {
            const auto& d=static_cast<const FunctionDecl&>(*item);
            if(d.attributes)return nullptr;
            w=d.declarator;b=d.declared;body=&d.body;
        }else if(item->kind==DeclKind::SpecialMember) {
            const auto& d=static_cast<const SpecialMemberDecl&>(*item);
            if(d.attributes||d.definition==bool(d.initializer))return nullptr;
            w=d.declarator;b=d.declared;body=&d.body;init=d.initializer;
        }else if(item->kind==DeclKind::Simple&&deleted) {
            const auto& d=static_cast<const SimpleDecl&>(*item);
            if(d.attributes||d.decomposition||d.declarators.size!=1)return nullptr;
            const auto& a=d.declarators[0];w=a.declarator;b=a.declared;init=a.initializer;
        }else return nullptr;
        const auto* f=function(b);
        if(!f||!b||!w||w->attributes||w->nested||w->suffixes.size!=1||!binding_identity(b)||!f->name||
           b->entity!=f||b->declared_in!=owner||b->introduced_by_using||b->invisible!=hidden||b->hidden||
           b->name!=f->name||b->kind!=BindingKind::Function||b->access!=access||
           f->owner!=owner||f->member!=(owner->kind==ScopeKind::Class)||f->is_static!=stat||!f->defined||
           f->is_virtual||f->is_constexpr!=ce||f->is_consteval||f->templated!=bool(t)||
           f->deleted!=deleted||f->defaulted!=defaulted||f->deletion_diagnostic||bool(f->befriending)!=hidden||
           f->nothrow!=nt||f->exception_spec!=nt||f->noexcept_pending||f->contracts||f->explicit_object||
           f->c_linkage||f->internal_linkage||f->default_arguments||!explicit_abi_supported(f)||
           f->overloadable||f->always_inline||f->gnu_inline||f->unavailable||
           f->builtin!=BuiltinFunction::None||f->allocation!=AllocationRole::None||
           graph_.symbol_attributes(f)||graph_.asm_label(f)||graph_.throw_specification(f)||
           !checked_type(f->type)||f->type->kind!=TypeKind::Function||f->type->variadic||
           f->type->ref!=RefQualifier::None||!checked_type(f->type->element)||f->type->param_count!=nargs||
           (nargs&&!f->type->params)||!f->parameters||f->parameters->ellipsis||
           f->parameters->has_defaults!=reset||f->parameters->parameters.size!=nargs||
           w->suffixes[0].parameters!=f->parameters)return nullptr;
        const auto* h=HeadOf(f);
        const auto* clause=RequiresClause(&w->suffixes[0]);
        const auto* pred=NativeStrictTemplateAudit::dormant_condition(analyzer_,f);
        const bool heading=t&&TemplateConstraint(*t);
        if(bool(pred)!=grouped||bool(clause)+unsigned(heading)!=unsigned(grouped))return nullptr;
        if(pred) {
            if(pred->head!=h||pred->normalized||pred->normalization_state!=FactState::NotStarted||
               pred->type_constraint_count||pred->trailing!=clause||
               pred->definition!=(heading?TemplateConstraint(*t):nullptr)||
               (h&&NativeStrictTemplateAudit::dormant_condition(analyzer_,h)!=pred)||
               !(shared?sh_.members:up_.members).insert(pred).second)return nullptr;
        }
        if(t&&shared) {
            if(!sh_head(*t,f,owner,templates,shared->pack))return nullptr;
        }else if(t) {
            const auto* def=templates==1&&t->parameters&&t->parameters->parameters.size==1?
                t->parameters->parameters[0]->default_type:nullptr;
            if(def&&!stat&&!(grouped&&f->constructor&&!ce&&nt))return nullptr;
            if(!up_head(*t,h,owner,templates,def,grouped)||f->template_parameters!=h->parameters[0]->owner)return nullptr;
        }
        if(init) {
            if(init->kind!=(deleted?InitializerKind::Delete:InitializerKind::Default)||init->expression||
               !init->arguments.empty()||(!deleted&&!defaulted)||f->body||f->scope||
               (body&&(body->body||body->ctor_initializer||body->try_block)))return nullptr;
        }else{
            if(deleted||defaulted||!body||!body->body||f->body!=body||body->try_block||body->reserved_call||
               (body->ctor_initializer&&!f->constructor)||!f->scope||f->scope->kind!=ScopeKind::Function||
               f->scope->entity!=f||f->scope->parent!=(hidden?
                 (f->befriending->entity?f->befriending->entity->scope:nullptr):t?f->template_parameters:owner))return nullptr;
            auto* arg=f->scope->bindings;
            for(unsigned i=0;i<nargs;++i,arg=arg->next) {
                if(!arg||arg->kind!=BindingKind::Parameter||!arg->entity||arg->entity->owner!=f->scope||
                   arg->entity->kind!=EntityKind::Parameter||!same_type(arg->type,arg->entity->type)||
                   !checked_type(f->type->params[i])||!same_type(arg->type,f->type->params[i])||
                   (arg->name?!exchange_parameter(f->scope,arg,arg->name,arg->type):bool(arg->declared_in)))return nullptr;
            }
            if(arg)return nullptr;
        }
        return (shared?sh_register(f):unique?up_register(f):quiet_method(f))?f:nullptr;
    }
    const Expr* up_requirement(const FunctionEntity* f) {
        const auto* q=NativeStrictTemplateAudit::dormant_condition(analyzer_,f);
        return q?bare(q->trailing?q->trailing:q->definition):nullptr;
    }
    static bool up_default(const FunctionEntity* f,const Identifier* type) {
        const auto* h=HeadOf(f);
        return h&&h->count==1&&h->defaults&&expected_param_name(invocation_name(h->defaults[0]),type);
    }
    static bool up_unary(const TypeId* t,const Identifier* p,TokenKind op) {
        return t&&t->specifiers.size==1&&view_named(t->specifiers[0],p)&&
            cast_reference_declarator(t->declarator,op,true,false);
    }
    bool up_address(const TemplateDecl& t,const Scope* ns) {
        const bool deleted=up_.next==UP::DeletedAddress;
        const bool pointer=up_.next==UP::Identity;
        const auto* f=up_method(&t,ns,1,1,!deleted,!deleted,deleted);
        if(!f||f->is_operator||f->is_explicit)return false;
        const auto* a=f->type->params[0];const auto* v=HeadOf(f)->parameters[0]->type;
        if(deleted)return f->name==up_.address->name&&IsVoid(f->type->element)&&
            a->kind==TypeKind::RValueReference&&a->element&&a->element->cv==kConst&&
            same_type(a->element->unqualified,v);
        if(!same_type(alloc_pointee(f->type->element),v)||!same_type(alloc_pointee(a,!pointer),v)||
           !f->scope->bindings->name||f->body->body->items.size!=1)return false;
        const auto* ret=inert_return(f->body->body->items[0]);
        if(pointer)return opt_id(ret,f->scope->bindings->name);
        const auto* call=alloc_call(ret,1);
        if(!alloc_builtin(call,GnuBuiltin::AddressOf)||!opt_id(call->arguments[0],f->scope->bindings->name))return false;
        up_.address=f;
        return true;
    }
    bool up_traits(const TemplateDecl& t,const Scope* ns) {
        if(!up_.traits) {
            if(t.declaration->kind!=DeclKind::Class)return false;
            const auto& s=static_cast<const ClassDecl&>(*t.declaration).specifier;
            if(s.kind!=DeclSpecKind::Elaborated||s.keyword!=TokenKind::KW_STRUCT||
               !plain_name(s.name)||s.name->qualified())return false;
            const auto* c=alloc_tag(ns,s.name->last().identifier);
            const auto* f=c?c->templ:nullptr;
            if(!f||f->role!=TemplateRole::Template||f->pattern||f->definition||f->definition_parameters||
               !f->partials||!f->partials->templ||f->partials->templ->next_partial||c->scope||c->complete||
               c->layout!=FactState::NotStarted||!up_head(t,f->head,ns,1)||!up_.members.insert(c).second)return false;
            up_.traits=c;
            return true;
        }
        const auto* w=alloc_spec(t);
        const auto* c=up_class(t,w,ns,1,5,up_.traits);
        if(!c||!c->empty||c->members||c->bases||c->dependent_bases||w->has_base_clause||
           up_.traits->templ->partials!=c||c->templ->argument_count!=1||!c->templ->arguments)return false;
        const auto* p=c->templ->head->parameters[0];
        if(!same_type(alloc_pointee(c->templ->arguments[0]),p->type))return false;
        const auto& m=w->members;
        const auto* a=alloc_member_alias(c,m[0]);
        const auto* b=alloc_member_alias(c,m[1]);
        const auto* diff=alloc_member_alias(c,m[2]);
        if(!a||a->name!=up_.member||!b||!diff||!same_type(alloc_pointee(a->declared->type),p->type)||
           !same_type(b->declared->type,p->type)||!wide_signed(diff->declared->type)||
           !m[3]||m[3]->kind!=DeclKind::Template)return false;
        const auto& r=static_cast<const TemplateDecl&>(*m[3]);
        const auto* alias=alloc_member_alias(c,r.declaration,true);
        const auto* entity=alias?static_cast<const AliasTemplateEntity*>(alias->declared->entity):nullptr;
        if(!entity||!up_head(r,entity->head,c->scope,1)||entity->head->alias_requests||
           !same_type(alloc_pointee(entity->type),entity->head->parameters[0]->type)||
           !up_.members.insert(entity).second)return false;
        const auto* f=up_method(m[4],c->scope,1,1,true,true,false,false,false,false,true);
        if(!f||!up_default(f,p->name)||!same_type(f->type->element,a->declared->type)||
           !same_type(alloc_pointee(f->type->params[0],true),HeadOf(f)->parameters[0]->type)||
           f->body->body->items.size!=2)return false;
        const auto& body=f->body->body->items;
        const auto* q=expected_id(alloc_condition(slot_declaration(body[0])));
        if(!q||q->components.size!=4||!element_namespace(f->scope,q,allocator_rt(),2,2)||
           !invoke_component(q->components[2],2)||!invoke_component(q->last(),0))return false;
        const auto& test=q->components[2];
        const auto* same=alloc_tag(allocator_rt(),test.identifier);
        if(!same||!same_type_patterns_.contains(same)||q->last().identifier!=predicate_value_name(same)||
           !selector_written_type_arg(test.arguments[0],p->name)||
           !selector_written_type_arg(test.arguments[1],HeadOf(f)->parameters[0]->name))return false;
        const auto* call=alloc_call(inert_return(body[1]),1);
        const auto* n=call?expected_id(call->callee):nullptr;
        return n&&plain_name(n)&&element_namespace(f->scope,n,ns,1)&&n->last().identifier==up_.address->name&&
            opt_id(call->arguments[0],f->scope->bindings->name);
    }
    const NameComponent* up_test(const Expr* e,const Scope* from,const ClassEntity* family,unsigned arity) {
        const auto* n=expected_id(e);
        const auto* base=same_type_base(family,family==up_.raw);
        if(!n||!base||!element_namespace(from,n,up_.detail,3,2)||!invoke_component(n->components[3],arity)||
           !invoke_component(n->last(),0)||!invoke_tag(family,up_.detail,n->components[3])||
           n->last().identifier!=trivial_copy_value_member(base->templ->pattern))return nullptr;
        return &n->components[3];
    }
    bool up_array_guard(const Decl* d,const Scope* from,const TemplateParameterEntity* p) {
        const ClassEntity* family=up_.array;
        const auto* x=up_test(slot_unary(alloc_condition(d),TokenKind::OP_LNOT),from,family,1);
        if(!x||!selector_written_type_arg(x->arguments[0],p->name))return false;
        const auto* form=analyzer_.existing_unary_class_specialization(family,p->type);
        if(up_.guard)return form==up_.guard;
        if(!up_form(form,family,p->type,nullptr,x->location,2))return false;
        up_.guard=form;
        return true;
    }
    bool up_converts(const Expr* e,const Identifier* from,const Identifier* to,bool pointer) {
        const auto* test=invoke_trait(e,GnuTrait::IsConvertible,2);
        if(!test)return false;
        return up_unary(test->types[0],from,pointer?TokenKind::OP_STAR:TokenKind::OP_LAND)&&
            (pointer?up_unary(test->types[1],to,TokenKind::OP_STAR):
                     expected_param_name(invocation_name(test->types[1]),to));
    }
    static const Name* up_param_class(const FunctionEntity* f) {
        if(!f||f->parameters->parameters.size!=1)return nullptr;
        const auto* d=f->parameters->parameters[0];
        if(!d||d->specifiers.empty()||d->specifiers.size>2)return nullptr;
        const auto& last=d->specifiers[d->specifiers.size-1];
        return last.kind==DeclSpecKind::Name?last.name:nullptr;
    }
    bool up_delete(const TemplateDecl& t) {
        const auto* w=alloc_spec(t);
        const auto* c=up_class(t,w,alloc_.api,1,5);
        if(!c||!c->empty||!c->user_declared_constructor||w->has_base_clause||c->members||
           c->bases||c->dependent_bases||c->templ->partials||c->templ->partial_positions)return false;
        const auto* p=c->templ->head->parameters[0];
        const auto& m=w->members;
        if(!up_array_guard(m[0],c->scope,p)||!alloc_guard(m[1],c->scope,p->name,true,2,c->templ->definition_ordinal))return false;
        const auto* init=up_method(m[2],c->scope,0,0,true,true,false,true);
        const auto* convert=up_method(m[3],c->scope,1,1,true,true,false,false,true);
        const auto* call=up_method(m[4],c->scope,1);
        if(!init||!init->constructor||init->is_explicit||!convert||!convert->constructor||
           convert->is_explicit||!convert->body->body->items.empty()||convert->body->ctor_initializer||
           !call||!call->is_operator||call->operator_token!=TokenKind::OP_LPAREN||call->type->function_cv!=kConst||
           !IsVoid(call->type->element)||!same_type(alloc_pointee(call->type->params[0]),p->type))return false;
        const auto* q=HeadOf(convert)->parameters[0];const auto* n=up_param_class(convert);
        const auto* type=alloc_pointee(convert->type->params[0],true,true);
        if(!n||n->components.size!=1||n->last().identifier!=c->name||!invoke_component(n->last(),1)||
           !selector_written_type_arg(n->last().arguments[0],q->name)||
           !up_converts(up_requirement(convert),q->name,p->name,true)||
           !up_form(invocation_instance(type,1),c,q->type,nullptr,n->location,0))return false;
        const auto& body=call->body->body->items;
        if(body.size!=3)return false;
        const auto* size=expected_binary(alloc_condition(slot_declaration(body[0])),TokenKind::OP_GT);
        const auto* e=slot_expression(body[2]);
        if(!size||!alloc_extent(size->left,p->name)||!expected_literal(size->right,"0")||
           !expected_size_pattern(alloc_condition(slot_declaration(body[1])),p->name,true)||
           !e||e->facts||e->kind!=ExprKind::Delete)return false;
        const auto& del=static_cast<const DeleteExpr&>(*e);
        if(del.global||del.array||!opt_id(del.operand,call->scope->bindings->name))return false;
        up_.dispose=c;return true;
    }
    bool up_nonreference(const Expr* e,const Scope* s,const Identifier* id,bool pointer=false,bool constraint=false) {
        const auto* n=expected_id(slot_unary(bare(e),TokenKind::OP_LNOT));
        // A requires-clause has an unnormalized, as-written name. Resolve
        // just its namespace and trait prefix, then the trailing value.
        if(!n||n->components.size!=4)return false;
        if(constraint) {
            auto trait=*n;
            trait.components.size=3;
            if(!element_namespace(s,&trait,allocator_rt(),2))return false;
        }else if(!element_namespace(s,n,allocator_rt(),2,2))return false;
        if(!invoke_component(n->components[2],1)||
           !invoke_component(n->last(),0)||!selector_written_type_arg(n->components[2].arguments[0],id))return false;
        const auto* c=alloc_tag(allocator_rt(),n->components[2].identifier);
        if(pointer) {
            const auto it=pointer_delegates_.find(c);
            return it!=pointer_delegates_.end()&&n->last().identifier==predicate_value_name(it->second.impl);
        }
        const auto it=reference_or_patterns_.find(c);
        return it!=reference_or_patterns_.end()&&n->last().identifier==trivial_copy_value_member(it->second.bool_primary);
    }
    bool up_callback_test(const Expr* e,const Scope* s,const TemplateParameterEntity* d,
                          const TemplateParameterEntity* p,bool first) {
        const auto* x=up_test(e,s,up_.callback,2);
        if(!x||!selector_written_type_arg(x->arguments[0],d->name)||!selector_written_type_arg(x->arguments[1],p->name))
            return false;
        const auto* c=analyzer_.existing_binary_class_specialization(up_.callback,d->type,p->type);
        return first?up_form(c,up_.callback,d->type,p->type,x->location,1):c&&up_.forms.contains(c);
    }
    bool up_call_test(const Expr* e,const Scope* s,const Identifier* d,const Identifier* p) {
        const ClassEntity* family=nullptr;
        const auto* x=opt_test(e,s,allocator_rt(),2,family);
        if(!x||!same_type_patterns_.contains(family)||!selector_void_default(x->arguments[1].type))return false;
        const auto* t=x->arguments[0].type;
        if(!t||!selector_empty_declarator(t->declarator)||t->specifiers.size!=1||
           t->specifiers[0].kind!=DeclSpecKind::Decltype)return false;
        const auto* call=alloc_call(t->specifiers[0].operand,1);
        if(!call)return false;
        const auto* target=slot_reference(call->callee,d,false);
        const auto* arg=alloc_call(call->arguments[0],0);
        const auto* n=arg?expected_id(arg->callee):nullptr;
        return target&&n&&element_namespace(s,n,allocator_rt(),2)&&n->last().identifier==target->name&&
            invoke_component(n->last(),1)&&!n->last().arguments[0].pack&&
            up_unary(n->last().arguments[0].type,p,TokenKind::OP_STAR);
    }
    bool up_checks(const ClassEntity* c,const ClassSpecifier& w) {
        const auto* p=c->templ->head->parameters[0];const auto* d=c->templ->head->parameters[1];
        const auto& m=w.members;
        const auto* s=c->scope;
        if(!up_array_guard(m[0],s,p))return false;
        const auto* a=expected_binary(alloc_condition(m[1]),TokenKind::OP_LAND);
        const auto* b=expected_binary(alloc_condition(m[2]),TokenKind::OP_LAND);
        const auto* left=b?expected_binary(b->left,TokenKind::OP_LAND):nullptr;
        const auto* right=b?expected_binary(b->right,TokenKind::OP_LOR):nullptr;
        const auto* test=expected_binary(alloc_condition(m[4]),TokenKind::OP_LOR);
        if(!a||!left||!right||!test||!up_nonreference(a->left,s,p->name)||!up_nonreference(left->left,s,d->name)||
           !up_nonreference(right->left,s,d->name,true)||!up_callback_test(right->right,s,d,p,true))return false;
        const ClassEntity* same=nullptr;
        const auto* v=opt_test(slot_unary(a->right,TokenKind::OP_LNOT),s,allocator_rt(),2,same);
        if(!v||!same_type_patterns_.contains(same)||!selector_written_type_arg(v->arguments[0],p->name)||
           !selector_void_default(v->arguments[1].type))return false;
        const auto* cv=opt_test(left->right,s,allocator_rt(),2,same);
        if(!cv||!same_type_patterns_.contains(same)||!selector_written_type_arg(cv->arguments[0],d->name)||
           !opt_cv(cv->arguments[1],s,d->name))return false;
        const auto* x=up_test(alloc_condition(m[3]),s,up_.raw,2);
        const Type* args[]={d->type->canonical,p->type->canonical};
        const auto* found=NativeStrictTemplateAudit::existing_family(analyzer_,up_.raw,args,2);
        const auto* raw=found&&found->kind==EntityKind::Class?static_cast<const ClassEntity*>(found):nullptr;
        if(!x||!selector_written_type_arg(x->arguments[0],d->name)||!selector_written_type_arg(x->arguments[1],p->name)||
           !up_form(raw,up_.raw,d->type,p->type,x->location,0,2)||!up_callback_test(test->left,s,d,p,false)||
           !up_call_test(test->right,s,d->name,p->name)||
           !exchange_trait(alloc_condition(m[5]),d->name,GnuTrait::IsNothrowDestructible))return false;
        return true;
    }
    bool up_ownership(const TemplateDecl& t) {
        const auto* w=alloc_spec(t);
        const auto* arg=t.parameters->parameters.size==2?t.parameters->parameters[1]->default_type:nullptr;
        const auto* n=invocation_name(arg);
        if(!n||n->components.size!=1||!invoke_component(n->last(),1)||n->last().identifier!=up_.dispose->name)return false;
        const auto* c=up_class(t,w,alloc_.api,2,34,nullptr,arg);
        if(!c||c->empty||!c->user_declared_constructor||c->bases||w->has_base_clause||c->dependent_bases||
           c->templ->partials||c->templ->partial_positions||c->member_count!=2||!c->members||!c->last_member||
           c->members->next!=c->last_member||!slot_public(w->members[8]))return false;
        const auto* p=c->templ->head->parameters[0];const auto* d=c->templ->head->parameters[1];
        const auto* del=analyzer_.existing_unary_class_specialization(up_.dispose,p->type);
        if(!selector_written_type_arg(n->last().arguments[0],p->name)||
           !up_form(del,up_.dispose,p->type,nullptr,n->location,1)||!up_checks(c,*w))return false;
        const auto& m=w->members;
        const auto* deleter=slot_field(c,m[6],c->members,Access::Private);
        const auto* pointer=slot_field(c,m[7],c->last_member,Access::Private);
        const auto* ptr=alloc_member_alias(c,m[9]);
        const auto* element=alloc_member_alias(c,m[10]);
        const auto* cleanup=alloc_member_alias(c,m[11]);
        if(!deleter||!pointer||!ptr||!element||!cleanup||!same_type(deleter->type,d->type)||
           !same_type(alloc_pointee(pointer->type),p->type)||ptr->name!=up_.member||
           !same_type(ptr->declared->type,pointer->type)||
           !same_type(element->declared->type,p->type)||!same_type(cleanup->declared->type,d->type))return false;
        up_.owner=c;up_.pointer=pointer->name;up_.deleter=deleter->name;
        for(unsigned i=0;i<22;++i) {
            const bool con=i==0||i==1||i==2||i==8||i==9||i==11||i==19;
            const bool deleted=i==5||i==6;
            const unsigned arity=i==3||i==4?2:i&&(i<12||i==19||i==21)?1:0;
            const unsigned h=i==1||i==2?1:i==8||i==11?2:0;
            const auto* f=up_method(m[12+i],c->scope,arity,h,false,!deleted,deleted,false,con,i==21);
            if(!f||f->is_explicit!=(i==2||i==16)||f->constructor!=(i<=8&&i!=6)||
               f->destructor!=(i==12)||f->type->function_cv!=(i==13||(i>=15&&i<=18)?kConst:0))return false;
            if(f->scope)for(auto* a=f->scope->bindings;a;a=a->next) {
                if(a->name&&graph_.names.find(c->scope,a->name))return false;
            }
            up_.op[i]=f;
        }
        return up_constructors()&&up_transfers();
    }
    bool up_conversion(const FunctionEntity* f,bool assign,const TemplateParameterEntity* p,
                       const TemplateParameterEntity* d) {
        const auto* h=HeadOf(f);
        const auto* u=h->parameters[0];
        const auto* other=h->parameters[1];
        const auto* q=up_requirement(f);
        const auto* outer=expected_binary(q,TokenKind::OP_LAND);
        const auto* inner=outer&&!assign?expected_binary(outer->left,TokenKind::OP_LAND):nullptr;
        if(!outer||(!assign&&(!inner||!up_converts(inner->right,other->name,d->name,false)))||
           !up_converts(assign?outer->left:inner->left,u->name,p->name,true)||
           !exchange_trait(outer->right,d->name,assign?GnuTrait::IsNothrowAssignable:GnuTrait::IsNothrowConstructible,
                           other->name))return false;
        const auto* type=f->type->params[0];
        const auto* n=up_param_class(f);
        if(type->kind!=TypeKind::RValueReference||!n||n->components.size!=1||!invoke_component(n->last(),2)||
           n->last().identifier!=up_.owner->name||!selector_written_type_arg(n->last().arguments[0],u->name)||
           !selector_written_type_arg(n->last().arguments[1],other->name))return false;
        const auto* c=invocation_instance(type->element,2);
        if(!assign)return up_form(c,up_.owner,u->type,other->type,n->location,1);
        return c&&up_.forms.contains(c)&&c->templ->pattern==up_.owner&&
            same_type(c->templ->arguments[0],u->type)&&same_type(c->templ->arguments[1],other->type);
    }
    bool up_noexcept(const Stmt* s,const Identifier* d,bool empty,bool move) {
        const auto* check=expected_noexcept(alloc_condition(slot_declaration(s)));
        if(!check||check->operand->kind!=ExprKind::FunctionalCast||check->operand->facts)return false;
        const auto& x=static_cast<const FunctionalCastExpr&>(*check->operand);
        if(x.type.size!=1||!view_named(x.type[0],d)||x.braced||x.aggregate||x.arguments.size!=unsigned(!empty))return false;
        return empty||(move?slot_reference(x.arguments[0],d,true):expected_written_declval(x.arguments[0],allocator_rt(),d,true));
    }
    static bool up_source_call(const Expr* e,const Identifier* member,const Identifier* source) {
        const auto* call=alloc_call(e,0);
        return call&&source&&opt_receiver(call->callee,member,source);
    }
    bool up_rvalue(const Type* ref,const Type* t) {
        return ref&&ref->kind==TypeKind::RValueReference&&ref->element&&!ref->element->cv&&same_type(ref->element,t);
    }
    // Validate each constructor in the declaration's original initializer
    // order. A converting move does not access private state in the source.
    bool up_construct(unsigned i,const TemplateParameterEntity* p,const TemplateParameterEntity* d) {
        const auto* f=up_.op[i];
        const auto* a=f->scope->bindings;
        const auto& body=f->body->body->items;
        const auto* list=f->body->ctor_initializer;
        if(!list||list->initializers.size!=(i==1?1u:2u)||!IsVoid(f->type->element)||
           (a&&(!a->name)!=(i==1)))return false;
        const auto& x=list->initializers[0];
        if(x.braced||x.list||x.pack)return false;
        if(i<=2) {
            if(i&&!up_default(f,d->name))return false;
            const auto* q=i?HeadOf(f)->parameters[0]:d;
            if(!up_nonreference(up_requirement(f),f->scope,q->name,true,i==0))return false;
            if(i==1)return body.empty()&&search_type(a->type,SearchType::Null)&&
                expected_param_name(x.name,up_.owner->name)&&x.arguments.empty();
        }
        const auto& y=list->initializers[1];
        if(y.braced||y.list||y.pack||y.arguments.size!=1||!expected_param_name(x.name,up_.deleter)||
           !expected_param_name(y.name,up_.pointer)||x.arguments.size!=unsigned(i>=3))return false;
        if(i==8) {
            if(!body.empty()||!up_conversion(f,false,p,d))return false;
        }else if(body.size!=1||!up_noexcept(body[0],d->name,i<=2,i>=4))return false;
        if(!i)return slot_nullptr(y.arguments[0]);
        if(i<=4) {
            if(!same_type(alloc_pointee(a->type),p->type)||!opt_id(y.arguments[0],a->name))return false;
            if(i==2)return true;
            const auto* b=a->next;
            if(!b||!b->name)return false;
            return i==3?(same_type(alloc_pointee(b->type,true,true),d->type)&&opt_id(x.arguments[0],b->name)):
                (up_rvalue(b->type,d->type)&&opt_id(opt_forwarded(f,x.arguments[0],true),b->name));
        }
        if(i==7&&!up_rvalue(a->type,up_.owner->type))return false;
        const auto* moved=opt_forwarded(f,x.arguments[0],true);
        return up_source_call(y.arguments[0],up_.op[20]->name,a->name)&&
            (i==8?up_source_call(moved,up_.op[14]->name,a->name):opt_receiver(moved,up_.deleter,a->name));
    }
    static bool up_self(const IfStmt* branch,const Identifier* name,bool equal) {
        const auto* cmp=branch?expected_binary(branch->condition.expression,equal?TokenKind::OP_EQ:TokenKind::OP_NE):nullptr;
        return cmp&&view_keyword(cmp->left,TokenKind::KW_THIS)&&opt_id(slot_unary(cmp->right,TokenKind::OP_AMP),name);
    }
    bool up_assign(unsigned i,const TemplateParameterEntity* p,const TemplateParameterEntity* d) {
        const auto* f=up_.op[i];
        if(!f->is_operator||f->operator_token!=TokenKind::OP_ASS||
           !same_type(alloc_pointee(f->type->element,true),up_.owner->type))return false;
        const auto* a=f->scope->bindings;
        const auto& body=f->body->body->items;
        if(body.size!=(i==11?3u:2u)||!opt_return_this(body[body.size-1]))return false;
        if(i==10)return !a->name&&search_type(a->type,SearchType::Null)&&
            slot_object_call(slot_expression(body[0]),up_.op[21]->name);
        const auto* branch=i==9?search_if(body[0]):nullptr;
        const auto* block=branch?search_block(branch->then_branch,2):nullptr;
        if(!a->name)return false;
        if(i==9) {
            if(!up_rvalue(a->type,up_.owner->type)||!up_self(branch,a->name,false)||!block||
               !exchange_trait(up_requirement(f),d->name,GnuTrait::IsNothrowAssignable))return false;
        }else if(!up_conversion(f,true,p,d))return false;
        const auto& ops=block?block->items:body;
        const auto* reset=alloc_call(slot_expression(ops[0]),1);
        const auto* set=expected_binary(slot_expression(ops[1]),TokenKind::OP_ASS,ExprKind::Assign);
        if(!reset||!opt_id(reset->callee,up_.op[21]->name)||
           !up_source_call(reset->arguments[0],up_.op[20]->name,a->name)||
           !set||!opt_id(set->left,up_.deleter))return false;
        const auto* moved=opt_forwarded(f,set->right,true);
        return i==9?opt_receiver(moved,up_.deleter,a->name):up_source_call(moved,up_.op[14]->name,a->name);
    }
    bool up_constructors() {
        const auto* p=up_.owner->templ->head->parameters[0];
        const auto* d=up_.owner->templ->head->parameters[1];
        for(unsigned i=0;i<=8;++i) {
            if(i==5||i==6) {
                const auto* f=up_.op[i];
                if(!same_type(alloc_pointee(f->type->params[0],true,true),up_.owner->type)||
                   (i==6&&(!f->is_operator||f->operator_token!=TokenKind::OP_ASS||
                            !same_type(alloc_pointee(f->type->element,true),up_.owner->type))))return false;
            }else if(!up_construct(i,p,d))return false;
        }
        for(unsigned i=9;i<=11;++i)if(!up_assign(i,p,d))return false;
        const auto* drop=up_.op[12];
        return drop->body->body->items.size==1&&slot_object_call(slot_expression(drop->body->body->items[0]),up_.op[21]->name);
    }
    // A pointer snapshot cannot shadow a field, argument or any operation
    // called later. No code in this family is selected for instantiation.
    const Identifier* up_snapshot(const FunctionEntity* f,const Stmt* s,const Identifier* exclude=nullptr) {
        const auto* decl=slot_declaration(s);
        if(!decl||decl->kind!=DeclKind::Simple)return nullptr;
        const auto& d=static_cast<const SimpleDecl&>(*decl);
        if(d.attributes||d.decomposition||d.specifiers.size!=1||d.declarators.size!=1||
           !view_named(d.specifiers[0],up_.member))return nullptr;
        const auto& x=d.declarators[0];
        if(!search_scalar_declarator(x.declarator)||!x.initializer||
           x.initializer->kind!=InitializerKind::Assign||!opt_id(x.initializer->expression,up_.pointer))return nullptr;
        const auto* id=x.declarator->name->last().identifier;
        const auto* b=x.declared;
        const auto* home=b?b->declared_in:nullptr;
        if(!id||id==exclude||graph_.names.find(up_.owner->scope,id)||!home||home->kind!=ScopeKind::Block||
           home->parent!=f->scope||home->directives||home->bindings!=b||b->next||b->name!=id||
           b->kind!=BindingKind::Variable||!b->entity||b->entity->kind!=EntityKind::Variable||
           b->entity->name!=id||b->entity->owner!=home||!same_type(b->entity->type,b->type)||
           !same_type(b->type,up_.owner->last_member->variable->type))return nullptr;
        return id;
    }
    static bool up_stop(const IfStmt* i) {
        return i&&i->then_branch&&i->then_branch->kind==StmtKind::Return&&!inert_return(i->then_branch);
    }
    bool up_swap(const FunctionEntity* f) {
        const auto& q=f->body->body->items;
        const auto* arg=f->scope->bindings;
        const auto* id=arg->name;
        const auto* d=up_.owner->templ->head->parameters[1];
        if(f->is_operator||f->name!=up_.adl||!IsVoid(f->type->element)||!id||q.size!=5||
           !same_type(alloc_pointee(arg->type,true),up_.owner->type)||!up_swappable(f,d->name))return false;
        const auto* guard=search_if(q[0]);
        const auto* exchange=alloc_call(slot_expression(q[1]),2);
        const auto* n=exchange?expected_id(exchange->callee):nullptr;
        if(!up_stop(guard)||!up_self(guard,id,true)||!plain_name(n)||!element_namespace(f->scope,n,up_.detail,3)||
           n->last().identifier!=up_.exchange->name||!opt_id(exchange->arguments[0],up_.deleter)||
           !opt_receiver(exchange->arguments[1],up_.deleter,id))return false;
        const auto* prior=up_snapshot(f,q[2],id);
        const auto* set=expected_binary(slot_expression(q[3]),TokenKind::OP_ASS,ExprKind::Assign);
        const auto* put=expected_binary(slot_expression(q[4]),TokenKind::OP_ASS,ExprKind::Assign);
        return prior&&set&&put&&opt_id(set->left,up_.pointer)&&opt_receiver(set->right,up_.pointer,id)&&
            opt_receiver(put->left,up_.pointer,id)&&opt_id(put->right,prior);
    }
    bool up_transfer(const FunctionEntity* f,bool reset) {
        const auto& q=f->body->body->items;
        const auto* a=f->scope->bindings;
        const auto* name=a?a->name:nullptr;
        if(f->is_operator||q.size!=(reset?4u:3u))return false;
        if(reset) {
            const auto* first=f->parameters->parameters[0];
            const auto* init=first?first->default_argument:nullptr;
            const auto* stop=search_if(q[0]);
            const auto* test=stop?expected_binary(stop->condition.expression,TokenKind::OP_EQ):nullptr;
            if(!IsVoid(f->type->element)||!name||!same_type(a->type,up_.owner->last_member->variable->type)||
               !init||init->kind!=InitializerKind::Assign||!slot_nullptr(init->expression)||
               !up_stop(stop)||!test||!opt_id(test->left,name)||!opt_id(test->right,up_.pointer))return false;
        }else if(!same_type(f->type->element,up_.owner->last_member->variable->type))return false;
        const auto* old=up_snapshot(f,q[reset],name);
        const auto* set=expected_binary(slot_expression(q[1+reset]),TokenKind::OP_ASS,ExprKind::Assign);
        if(!old||!set||!opt_id(set->left,up_.pointer))return false;
        if(!reset)return slot_nullptr(set->right)&&opt_id(inert_return(q[2]),old);
        // Preserve self-reset and the order of install then dispose.
        const auto* guard=search_if(q[3]);
        const auto* drop=guard?alloc_call(slot_expression(guard->then_branch),1):nullptr;
        return opt_id(set->right,name)&&drop&&opt_id(guard->condition.expression,old)&&
            opt_id(drop->callee,up_.deleter)&&opt_id(drop->arguments[0],old);
    }
    bool up_transfers() {
        const auto* p=up_.owner->templ->head->parameters[0];
        const auto* d=up_.owner->templ->head->parameters[1];
        for(unsigned i=13;i<=18;++i) {
            const auto* f=up_.op[i];
            const auto* type=f->type->element;
            const auto& q=f->body->body->items;
            if(q.size!=1||f->conversion!=(i==16))return false;
            const auto* result=inert_return(q[0]);
            if(i==13||i==18) {
                if(f->is_operator!=(i==18)||(i==18&&f->operator_token!=TokenKind::OP_ARROW)||
                   !same_type(alloc_pointee(type),p->type)||!opt_id(result,up_.pointer))return false;
            }else if(i<=15) {
                if(f->is_operator||f->name!=up_.op[14]->name||!same_type(alloc_pointee(type,true,i==15),d->type)||
                   !opt_id(result,up_.deleter))return false;
            }else if(i==16) {
                const auto* cmp=expected_binary(result,TokenKind::OP_NE);
                if(!opt_bool(type)||!cmp||!opt_id(cmp->left,up_.pointer)||!slot_nullptr(cmp->right))return false;
            }else if(!f->is_operator||f->operator_token!=TokenKind::OP_STAR||
                     !same_type(alloc_pointee(type,true),p->type)||!opt_id(slot_unary(result,TokenKind::OP_STAR),up_.pointer))
                return false;
        }
        return up_swap(up_.op[19])&&up_transfer(up_.op[20],false)&&up_transfer(up_.op[21],true);
    }
    bool up_swappable(const FunctionEntity* f,const Identifier* d) {
        const auto* e=up_requirement(f);
        const auto* n=expected_id(e);
        if(e&&e->kind==ExprKind::Concept)n=static_cast<const IdExpr*>(e)->name;
        return n&&element_namespace(f->scope,n,up_.detail,3)&&invoke_component(n->last(),1)&&
            n->last().identifier==up_.condition->name&&selector_written_type_arg(n->last().arguments[0],d)&&
            (!e->facts||(!e->facts->conversion&&e->facts->flags==kValueDependentUse&&
                          (!e->facts->entity||e->facts->entity==up_.condition)));
    }
    bool up_nonmember(const TemplateDecl& t) {
        const bool swap=up_.next==UP::Swap;
        const auto* f=up_method(&t,alloc_.api,2,2,false,true,false,false,swap);
        if(!f||f->type->function_cv||f->body->body->items.size!=1)return false;
        const auto* h=HeadOf(f);
        const auto* args=f->scope->bindings;
        const auto* body=f->body->body->items[0];
        const auto* x=h->parameters[0];const auto* y=h->parameters[1];
        const bool reversed=up_.next==UP::RightEqual||up_.next==UP::RightUnequal;
        const auto* type=alloc_pointee(f->type->params[reversed],true,!swap);
        const auto* form=invocation_instance(type,2);
        const auto* param=f->parameters->parameters[reversed];
        const auto* n=param&&param->specifiers.size==(swap?1u:2u)&&param->specifiers[!swap].kind==DeclSpecKind::Name?
            param->specifiers[!swap].name:nullptr;
        if(!n||n->components.size!=1||!invoke_component(n->last(),2)||n->last().identifier!=up_.owner->name||
           !selector_written_type_arg(n->last().arguments[0],x->name)||
           !selector_written_type_arg(n->last().arguments[1],y->name))return false;
        if(swap) {
            if(f->is_operator||!IsVoid(f->type->element)||f->name!=up_.adl||!up_swappable(f,y->name)||
               !same_type(type,alloc_pointee(f->type->params[1],true))||
               !up_form(form,up_.owner,x->type,y->type,n->location,5))return false;
            const auto* call=alloc_call(slot_expression(body),1);
            return call&&opt_receiver(call->callee,up_.op[19]->name,args->name)&&opt_id(call->arguments[0],args->next->name);
        }
        const bool equal=up_.next<UP::LeftUnequal;
        const auto* value=(reversed?args->next:args)->name;
        const auto* e=inert_return(body);
        return form&&up_.forms.contains(form)&&same_type(form->templ->arguments[0],x->type)&&
            same_type(form->templ->arguments[1],y->type)&&f->is_operator&&
            f->operator_token==(equal?TokenKind::OP_EQ:TokenKind::OP_NE)&&opt_bool(f->type->element)&&
            search_type(f->type->params[!reversed],SearchType::Null)&&!(reversed?args:args->next)->name&&
            opt_id(equal?slot_unary(e,TokenKind::OP_LNOT):opt_cast(e),value);
    }
    bool up_factory(const TemplateDecl& t) {
        const auto* f=alloc_function(&t,alloc_.api,2,1,false,false,true);
        if(!f||!up_register(f)||f->is_operator||f->body->body->items.size!=3)return false;
        const auto* a=f->type->params[0];
        const auto* p=HeadOf(f)->parameters[0];
        const auto* u=HeadOf(f)->parameters[1];
        const auto& w=static_cast<const FunctionDecl&>(*t.declaration);
        const auto* n=w.specifiers.size==1&&w.specifiers[0].kind==DeclSpecKind::Name?w.specifiers[0].name:nullptr;
        const auto* del=analyzer_.existing_unary_class_specialization(up_.dispose,p->type);
        if(!n||n->components.size!=1||!invoke_component(n->last(),1)||n->last().identifier!=up_.owner->name||
           !selector_written_type_arg(n->last().arguments[0],p->name)||!del||!up_.forms.contains(del)||
           !up_form(invocation_instance(f->type->element,2),up_.owner,p->type,del->type,n->location,1,1)||
           a->kind!=TypeKind::Expansion||!a->element||a->element->kind!=TypeKind::RValueReference||
           !same_type(a->element->element,u->type))return false;
        const auto& body=f->body->body->items;
        if(!up_array_guard(slot_declaration(body[0]),f->scope,p)||
           !expected_size_pattern(alloc_condition(slot_declaration(body[1])),p->name,true))return false;
        const auto* e=inert_return(body[2]);
        if(!e||e->kind!=ExprKind::FunctionalCast||e->facts)return false;
        const auto& cast=static_cast<const FunctionalCastExpr&>(*e);
        const auto* tn=cast.type.size==1&&cast.type[0].kind==DeclSpecKind::Name?cast.type[0].name:nullptr;
        if(!tn||tn->components.size!=1||tn->last().identifier!=up_.owner->name||!invoke_component(tn->last(),1)||
           !selector_written_type_arg(tn->last().arguments[0],p->name)||
           cast.braced||cast.aggregate||cast.arguments.size!=1||!cast.arguments[0]||
           cast.arguments[0]->kind!=ExprKind::New||cast.arguments[0]->facts)return false;
        const auto& create=static_cast<const NewExpr&>(*cast.arguments[0]);
        return !create.global&&!create.has_placement&&create.placement.empty()&&!create.parenthesized_type&&
            !create.constructor&&!create.deallocation&&!create.count&&!create.implicit_alignment&&
            expected_param_name(invocation_name(create.type),p->name)&&create.initializer&&
            create.initializer->kind==InitializerKind::Parenthesized&&create.initializer->arguments.size==1&&
            slot_forward_pack(create.initializer->arguments[0],f,f->scope->bindings);
    }
    bool up_step(const TemplateDecl& t,const Scope* ns) {
        const auto* w=alloc_spec(t);
        switch(up_.next) {
        case UP::Callback:{
            if(!ns||!w||!w->name||w->name->components.size!=1||!w->members.empty()||w->bases.size!=1||ns->parent!=allocator_rt()||
               t.parameters->parameters.size!=2||w->name->last().has_arguments)return false;
            const auto* c=selector_definition(w,t.location);
            const auto* f=c?c->templ:nullptr;
            const auto* p=f?f->partials:nullptr;
            for(unsigned i=0;i<4;++i) {
                if(!p||!p->templ||p->templ->pattern!=c)return false;
                p=p->templ->next_partial;
            }
            if(p||!up_bool_base(c,false)||!up_class(t,w,ns,2,0))return false;
            up_.callback=c;up_.detail=ns;
            return true;
        }
        case UP::VoidCallback:case UP::IntCallback:case UP::VoidSafe:case UP::IntSafe:return up_callback(t,ns);
        case UP::Requirement:return up_concept(t,ns);
        case UP::Exchange:return up_exchange(t,ns);
        case UP::Array:case UP::Unbounded:case UP::Bounded:return up_array(t,ns);
        case UP::Raw:case UP::RawPartial:return up_raw(t,ns,up_.next==UP::RawPartial);
        case UP::Address:case UP::DeletedAddress:case UP::Identity:return ns==alloc_.api&&up_address(t,ns);
        case UP::Traits:case UP::TraitPointer:return ns==alloc_.api&&up_traits(t,ns);
        case UP::Delete:return ns==alloc_.api&&up_delete(t);
        case UP::Owner:return ns==alloc_.api&&up_ownership(t);
        case UP::Swap:case UP::LeftEqual:case UP::RightEqual:case UP::LeftUnequal:case UP::RightUnequal:
            return ns==alloc_.api&&up_nonmember(t);
        case UP::Factory:return ns==alloc_.api&&up_factory(t);
        default:return false;
        }
    }
    bool up_declaration(const TemplateDecl& t,const Scope* ns) {
        if(alloc_.next!=DormantAllocator::Done||!tag_mode(ns)||!t.parameters||!t.declaration||
           up_.next==UP::Complete||!up_step(t,ns))return false;
        up_.next=static_cast<UP::Stage>(up_.next+1);
        return true;
    }
    bool up_related(const Entity* e) const {
        if(!e)return false;
        if(up_.members.contains(e))return true;
        const auto* s=e->owner;
        if(!s||s->kind!=ScopeKind::Class||!s->entity||s->entity->kind!=EntityKind::Class)return false;
        const auto* c=static_cast<const ClassEntity*>(s->entity);
        return up_.members.contains(c)||(c->templ&&up_.members.contains(c->templ->pattern));
    }
    bool up_demand(const Entity* e) const {
        if(!e||up_related(e))return true;
        if(e->kind==EntityKind::Function) {
            const auto* f=static_cast<const FunctionEntity*>(e);
            return up_related(f->primary)||up_related(PatternOf(f));
        }
        if(e->kind==EntityKind::Class) {
            const auto* c=static_cast<const ClassEntity*>(e);
            return c->templ&&up_related(c->templ->pattern);
        }
        if(e->kind==EntityKind::Variable) {
            const auto* v=static_cast<const VariableEntity*>(e);
            return v->templ&&up_related(v->templ->pattern);
        }
        return false;
    }
    // Check every actual full and defaulted cache key without probing new
    // arguments. No new definition, constraint or implicit demand is allowed.
    bool up_instance(const SpecializationKey& key,const Entity* entity) {
        if(entity->kind==EntityKind::Class) {
            const auto* c=static_cast<const ClassEntity*>(entity);
            auto i=up_.forms.find(c);
            if(i!=up_.forms.end()) {
                auto& form=i->second;
                const auto* facts=c->templ;
                const bool full=key.count==form.arity;
                const unsigned bit=full?1:2;
                if(!key.count||!key.arguments||key.primary!=facts->pattern||(form.observed&bit)||
                   full!=(key.arguments==facts->arguments)||(!full&&key.count!=form.short_count))return false;
                for(unsigned j=0;j<key.count;++j)if(key.arguments[j]!=facts->arguments[j])return false;
                form.observed|=bit;
                return true;
            }
        }
        return !up_demand(key.primary)&&!up_demand(entity);
    }
    bool up_complete() {
        if(!up_.callback)return true;
        const auto* uses=analyzer_.native_function_uses();
        if(!uses||up_.next!=UP::Complete||up_.forms.size()!=8||up_.functions.size()!=36||
           !NativeStrictTemplateAudit::dormant_constraints(analyzer_,budget_,up_.members))return false;
        unsigned keys=0;
        for(const auto& [c,form]:up_.forms) {
            if(!step(UINT32_MAX)||form.observed!=(form.short_count?3u:1u))return false;
            keys+=1+bool(form.observed&2);
        }
        for(const auto& u:*uses)
            if(!step(UINT32_MAX)||(u.caller&&up_demand(u.caller))||up_demand(u.target))return false;
        for(auto* f:analyzer_.explicit_instantiations())if(!step(UINT32_MAX)||up_demand(f))return false;
        for(auto* c:analyzer_.explicit_class_instantiations())if(!step(UINT32_MAX)||up_demand(c))return false;
        for(auto* v:analyzer_.demanded_variables())if(!step(UINT32_MAX)||up_demand(v))return false;
        for(auto* f:up_.functions)
            if(!step(UINT32_MAX)||!alloc_quiet(f)||definitions_.contains(f)||template_patterns_.contains(f))return false;
        if(keys!=10)return false;
        out_.lookup_identity_checks+=keys+up_.functions.size();
        out_.dormant_unique_functions.assign(up_.functions.begin(),up_.functions.end());
        out_.dormant_unique_formations=up_.forms.size();
        out_.dormant_unique_keys=keys;
        return true;
    }
