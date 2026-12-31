// SPDX-License-Identifier: Apache-2.0
// A closed family of declarations for a bounded integral pack. Verify
// the sequence, the two Boolean dispatches and the four alias templates.
// The N-1 expressions are checked as dependent placeholders and the
// two alias substitutions must still be pending. Count subsequent uses
// at the consumer, including hits on an already interned substitution.
    struct Sequence {
        enum Phase { Initial,Index,Generator,End,Step,Bound,Valid,Invalid,Make,Count,Pack,Complete };
        Phase phase=Initial;
        const Scope* owner=nullptr;
        const ClassEntity *list=nullptr,*generator=nullptr,*bound=nullptr;
        const Identifier* result=nullptr;
        const Type* size=nullptr;
        const AliasTemplateEntity *index=nullptr,*make=nullptr,*count=nullptr,*pack=nullptr;
        std::unordered_map<const AliasTemplateEntity*,unsigned> requests;
        const ClassEntity *valid=nullptr,*step=nullptr,*last=nullptr;
        unsigned root_loc=0,step_loc=0,last_loc=0;
        // Two independent routes can intern the same concrete list.
        std::unordered_map<const ClassEntity*,unsigned> produced;
        struct Stage {
            const ClassEntity *result,*instance;
            unsigned outstanding;
        };
        std::unordered_map<unsigned,Stage> stages;
        const TemplateParameterEntity* condition=nullptr;
        std::unordered_map<const ClassEntity*,unsigned> expected;
    } sequence_;
    enum class IndexKind { Declared,Sequence,Storage,Indexed,Enclosed };
    bool sequence_head(const TemplateDecl& t,const TemplateHead* h,const Scope* owner,
                       unsigned type_count,bool extent,bool test,bool pack,
                       IndexKind indices=IndexKind::Declared) {
        return h&&NativeStrictTemplateAudit::unconstrained(analyzer_,h)&&
            sequence_parameters(t,h,owner,type_count,extent,test,pack,indices);
    }
    // Only the formal parameter list. The caller must separately check the
    // exact head constraint, or prove its absence via sequence_head.
    bool sequence_parameters(const TemplateDecl& t,const TemplateHead* h,const Scope* owner,
                             unsigned type_count,bool extent,bool test,bool pack,IndexKind indices,
                             const Expr* last_default=nullptr,const Scope* home=nullptr) {
        // Indexed projections put the position before the element type.
        const unsigned first=indices==IndexKind::Indexed?1:0;
        if(first&&(type_count!=1||test||pack))return false;
        const auto size=first+type_count+extent+test+pack;
        if(!size||!h||!isolated_at(owner,h->ordinal)||!h->parameters||h->count!=size||t.parameters->parameters.size!=size||
           h->trailing_pack!=size-unsigned(pack))return false;
        const auto* scope=h->parameters[0]?h->parameters[0]->owner:nullptr;
        if(!scope||scope->kind!=ScopeKind::TemplateParameters||scope->parent!=owner||scope->directives)return false;
        for(unsigned i=0;i<size;++i) {
            const auto* p=h->parameters[i];
            const auto* w=t.parameters->parameters[i];
            const auto* init=i+1==size?last_default:nullptr;
            if(!p||!w||p->owner!=scope||!p->name||(h->defaults&&h->defaults[i])||
               (h->default_values?h->default_values[i]:nullptr)!=init)return false;
            if(i>=first&&i<first+type_count) {
                if(!selector_type_head(w,p,scope,i,false,nullptr,nullptr))return false;
            }else if(i==2&&test) {
                if(!selector_bool_head(w,p,scope,true,i))return false;
            }else {
                const auto* canonical=p->canonical;
                const auto* e=graph_.names.find(scope,p->name);
                const auto* b=e?e->value:nullptr;
                if(!canonical||canonical->canonical!=canonical||!canonical->non_type||canonical->pack!=p->pack||
                   canonical->index!=i||canonical->depth!=p->depth||!same_type(canonical->type,p->type)||
                   !p->non_type||p->template_template||p->index!=i||p->pack!=(i==h->trailing_pack)||
                   w->pack!=p->pack||nttp_name(w)!=p->name||w->default_value!=init||w->default_type||
                   w->specifiers.size!=1||w->specifiers[0].kind!=DeclSpecKind::Name||!checked_type(p->value_type)||
                   !b||b->kind!=BindingKind::TemplateValue||b->entity!=p||b->declared_in!=scope||
                   !same_type(b->type,p->value_type))return false;
                const auto* n=w->specifiers[0].name;
                if(indices!=IndexKind::Declared) {
                    if(!sequence_index_type(n,scope,home?home:owner,h->ordinal,p->value_type,indices))return false;
                }else if(type_count) {
                    if(!expected_param_name(n,h->parameters[0]->name)||!same_type(p->value_type,h->parameters[0]->type))return false;
                }else if(!sequence_size(n,p->value_type,scope,owner))return false;
            }
        }
        return true;
    }
    bool sequence_size(const Name* n,const Type* type,const Scope* lexical,const Scope* owner) {
        if(!wide_unsigned(type)||type->cv||!plain_name(n)||n->qualified()||
           !element_lookup(lexical,owner,n->last().identifier,n->location))return false;
        const auto* e=graph_.names.find(owner,n->last().identifier);
        const auto* b=e?e->type:nullptr;
        return b&&!e->value&&b->kind==BindingKind::TypeAlias&&b->declared_in==owner&&same_type(b->type,type);
    }
    bool sequence_method(const FunctionDecl& d,const ClassEntity* c,const TemplateParameterEntity* pack) {
        const auto* b=d.declared;
        const auto* f=function(b);
        if(!f||b->access!=Access::Public||f->owner!=c->scope||!probe_name(d.declarator,b,c->scope,true)||
           !binding_identity(b)||!f->defined||!f->member||!f->is_static||!f->is_inline||!f->inline_member||
           !f->is_constexpr||!f->nothrow||!f->exception_spec||f->noexcept_pending||f->is_consteval||
           f->templated||f->instantiated||f->is_virtual||f->deleted||f->defaulted||f->is_operator||
           f->default_arguments||f->unanalyzed_body||f->used||f->definition_demanded||f->demands||f->demand_node||
           !explicit_abi_supported(f)||!checked_type(f->type)||f->type->kind!=TypeKind::Function||
           f->type->function_cv||f->type->variadic||f->type->param_count||!checked_type(f->type->element)||
           f->body!=&d.body||!d.body.body||d.body.body->items.size!=1||d.body.body->function_body_syntax!=kOrdinaryReturn||
           d.attributes||d.body.ctor_initializer||d.body.try_block||d.body.reserved_call||d.specifiers.size!=3||
           d.specifiers[0].kind!=DeclSpecKind::Keyword||d.specifiers[0].keyword!=TokenKind::KW_STATIC||
           d.specifiers[1].kind!=DeclSpecKind::Keyword||d.specifiers[1].keyword!=TokenKind::KW_CONSTEXPR||
           d.specifiers[2].kind!=DeclSpecKind::Name||!sequence_size(d.specifiers[2].name,f->type->element,c->scope,c->owner))
            return false;
        const auto& suffix=d.declarator->suffixes[0];
        const auto* value=inert_return(d.body.body->items[0]);
        if(suffix.kind!=DeclaratorSuffixKind::Function||suffix.qualifiers.size!=1||
           suffix.qualifiers[0].kind!=FunctionQualifierKind::Noexcept||suffix.qualifiers[0].has_operand||
           suffix.qualifiers[0].noexcept_operand||!f->parameters||suffix.parameters!=f->parameters||
           !f->parameters->parameters.empty()||f->parameters->ellipsis||!value||value->facts||
           value->kind!=ExprKind::SizeofPack||static_cast<const SizeofPackExpr*>(value)->pack!=pack->name||
           !element_lookup(c->scope,pack->owner,pack->name,d.location))return false;
        sequence_.size=f->type->element;
        return true;
    }
    // Eleven standard non-bool integer spellings, exactly once each.
    static unsigned sequence_rank(const TemplateArgument& arg) {
        const auto* type=arg.type;
        if(arg.pack||arg.expression||!integer_keywords(type))return 0;
        const auto& s=type->specifiers;
        const bool sign=s[0].keyword==TokenKind::KW_SIGNED;
        const bool u=s[0].keyword==TokenKind::KW_UNSIGNED;
        const unsigned i=sign||u;
        if(i>=s.size)return 0;
        if(s[i].keyword==TokenKind::KW_CHAR)return s.size==i+1?1u<<unsigned(i+u):0;
        if(sign)return 0;
        unsigned n=0;
        if(s.size==i+1) {
            if(s[i].keyword==TokenKind::KW_SHORT)n=3;
            if(s[i].keyword==TokenKind::KW_INT)n=5;
            if(s[i].keyword==TokenKind::KW_LONG)n=7;
        }else if(s.size==i+2&&s[i].keyword==TokenKind::KW_LONG&&s[i+1].keyword==TokenKind::KW_LONG)n=9;
        return n?1u<<(n+u):0;
    }
    const Scope* direct_child_namespace(const Scope* owner,const NameComponent& part) {
        if(!owner||part.kind!=NameComponentKind::Identifier||part.template_keyword||part.has_arguments)return nullptr;
        const auto* e=graph_.names.find(owner,part.identifier);
        const auto* b=e?e->type:nullptr;
        if(!b||b->kind!=BindingKind::Namespace||b->introduced_by_using||b->declared_in!=owner||e->value||
           !b->entity||b->entity->kind!=EntityKind::Namespace||b->entity->owner!=owner||b->entity->name!=part.identifier)
            return nullptr;
        return static_cast<const NamespaceEntity*>(b->entity)->scope;
    }
    bool sequence_assertion(const Expr* expr,const ClassEntity* cls,const Identifier* type) {
        unsigned mask=0;
        const ClassEntity* primary=nullptr;
        for(unsigned i=11;i;--i) {
            const auto* both=expected_binary(expr,TokenKind::OP_LOR);
            if(bool(both)!=(i>1))return false;
            const auto* n=expected_id(both?both->right:expr);
            if(!n||n->components.size!=4)return false;
            const auto* ns=direct_child_namespace(graph_.global,n->components[0]);
            const auto* target=direct_child_namespace(ns,n->components[1]);
            if(!target||!element_namespace(cls->scope,n,target,2,2,cls->templ->definition_ordinal)||n->last().kind!=NameComponentKind::Identifier||
               n->last().template_keyword||n->last().has_arguments)return false;
            const auto& id=n->components[2];
            if(id.kind!=NameComponentKind::Identifier||id.template_keyword||!id.has_arguments||
               id.arguments.size!=2||!selector_written_type_arg(id.arguments[0],type))return false;
            const auto* e=graph_.names.find(target,id.identifier);
            const auto* b=e?e->type:nullptr;
            if(!b||b!=e->tag||e->value||!IsClassTemplate(b)||b->introduced_by_using||b->declared_in!=target)return false;
            const auto* c=static_cast<const ClassEntity*>(b->entity);
            const auto it=same_type_patterns_.find(c);
            if((primary&&primary!=c)||it==same_type_patterns_.end()||!it->second.partial||
               n->last().identifier!=predicate_value_name(c))return false;
            primary=c;
            mask|=sequence_rank(id.arguments[1]);
            expr=both?both->left:nullptr;
        }
        return mask==2047;
    }
    bool sequence_list(const TemplateDecl& td,const Scope* owner,const ClassSpecifier& w) {
        if(w.members.size!=3||w.has_base_clause||!w.members[0]||!w.members[1]||!w.members[2]||
           w.members[0]->kind!=DeclKind::StaticAssert||w.members[1]->kind!=DeclKind::Alias||
           w.members[2]->kind!=DeclKind::Function)return false;
        const auto* cls=shape_skeleton(td,owner,&w);
        if(!cls||cls->templ->pattern||cls->templ->partials||cls->templ->partial_positions||
           !sequence_head(td,cls->templ->head,owner,true,false,false,true))return false;
        const auto* params=cls->templ->head->parameters;
        if(!sequence_assertion(shape_assertion(w.members[0]),cls,params[0]->name)||
           !selector_member(cls,static_cast<const AliasDecl&>(*w.members[1]),params[0])||
           !sequence_method(static_cast<const FunctionDecl&>(*w.members[2]),cls,params[1]))return false;
        sequence_.owner=owner;sequence_.list=cls;
        return type_only_patterns_.insert(cls).second;
    }
    bool sequence_forward(const TemplateDecl& td,const Scope* owner,const DeclSpecifier& spec,bool generator) {
        const auto* n=spec.name;
        if(spec.keyword!=TokenKind::KW_STRUCT||!plain_name(n)||n->qualified()||owner->parent!=sequence_.owner||
           !owner->entity||owner->entity->kind!=EntityKind::Namespace||!owner->entity->name)return false;
        const auto* entry=graph_.names.find(owner,n->last().identifier);
        const auto* b=entry?entry->tag:nullptr;
        if(!b||entry->type!=b||entry->value||!IsClassTemplate(b)||b->introduced_by_using||b->declared_in!=owner)return false;
        const auto* c=static_cast<const ClassEntity*>(b->entity);
        const auto* f=c->templ;
        if(c->owner!=owner||c->name!=b->name||c->key!=TokenKind::KW_STRUCT||c->complete||c->scope||
           c->layout!=FactState::NotStarted||!same_type(b->type,c->type)||f->pattern||f->definition||
           f->definition_parameters||f->explicit_instantiation||f->extern_instantiation||f->explicit_specialization||
           f->alias_stand_in||!sequence_head(td,f->head,owner,true,true,true,generator))return false;
        if(generator)sequence_.generator=c;
        else if(owner==sequence_.generator->owner)sequence_.bound=c;
        else return false;
        return type_only_patterns_.insert(c).second;
    }
    bool sequence_pack(const Type* type,unsigned n,const TemplateParameterEntity* pack) {
        if(!checked_type(type)||type->kind!=TypeKind::Pack||type->param_count!=n)return false;
        if(!n)return true;
        const auto* e=type->params?type->params[n-1]:nullptr;
        return pack&&pack->canonical&&checked_type(e)&&e->kind==TypeKind::Expansion&&
            same_type(e->element,pack->type)&&e->element->entity==pack->canonical;
    }
    static bool sequence_value(const TemplateArgument& a,const Identifier* id,bool pack=false) {
        return a.pack==pack&&!a.type&&a.expression&&a.expression->kind==ExprKind::Id&&unqualified_id(a.expression,id);
    }
    static bool sequence_compare(const Expr* expr,const Identifier* id,TokenKind op,std::string_view literal) {
        const auto* b=expected_binary(expr,op);
        return b&&unqualified_id(b->left,id)&&expected_literal(b->right,literal);
    }
    static bool sequence_limit(const Expr* expr,const Identifier* id) {
        const auto* b=expected_binary(expr,TokenKind::OP_LAND);
        return b&&sequence_compare(b->left,id,TokenKind::OP_GE,"0")&&sequence_compare(b->right,id,TokenKind::OP_LE,"128");
    }
    static const TemplateParameterEntity* sequence_placeholder(const Type* type,const Expr* expr,const Scope* scope) {
        if(!type||type->kind!=TypeKind::TemplateParameter||!type->entity||
           type->entity->kind!=EntityKind::TemplateParameter)return nullptr;
        const auto* p=static_cast<const TemplateParameterEntity*>(type->entity);
        return p->non_type&&!p->pack&&!p->template_template&&p->canonical==p&&!p->named&&!p->qualifier&&
            p->expression==expr&&p->expression_scope==scope&&!p->pending?p:nullptr;
    }
    const ClassTemplateFacts* sequence_form(const Type* type,const ClassEntity* primary,unsigned loc,bool short_key=false) {
        if(!checked_type(type)||type->kind!=TypeKind::Class||type->cv)return nullptr;
        const auto* c=ClassOf(type);const auto* f=c?c->templ:nullptr;
        if(!f||f->pattern!=primary||f->role!=TemplateRole::Specialization||!f->dependent||
           f->argument_count!=primary->templ->head->count||!f->arguments||f->definition||f->partial||
           f->dependent_repeats||f->specialization_location!=loc||f->definition_parameters||
           f->definition_state!=FactState::NotStarted||f->alias_stand_in||f->explicit_specialization||
           f->explicit_instantiation||f->extern_instantiation||c->complete||c->scope||c->members||
           c->layout!=FactState::NotStarted||c->name!=primary->name||c->owner!=primary->owner||
           !same_type(type,c->type)||!sequence_.expected.emplace(c,short_key?3u:1u).second)return nullptr;
        return f;
    }
    const Type* sequence_qualified(const Type* t,const Identifier* id) {
        if(!t||t->kind!=TypeKind::TemplateParameter||t->cv||!t->entity||
           t->entity->kind!=EntityKind::TemplateParameter)return nullptr;
        const auto* p=static_cast<const TemplateParameterEntity*>(t->entity);
        return !p->non_type&&!p->pack&&!p->template_template&&!p->expression&&p->name==id&&
            p->canonical&&p->canonical->name==id&&same_type(p->qualifier,p->canonical->qualifier)?p->qualifier:nullptr;
    }
    static bool sequence_id(const NameComponent& id,const Entity* e,unsigned count) {
        return id.kind==NameComponentKind::Identifier&&id.identifier==e->name&&!id.template_keyword&&
            id.has_arguments&&!id.expanded&&id.arguments.size==count;
    }
    bool sequence_partial_result(const AliasDecl& alias,const ClassEntity* c,bool generator,bool end) {
        if(alias.attributes||!iterator_alias_binding(c,alias.declared,alias.name))return false;
        const auto* type=alias.declared->type;
        const auto* p=c->templ->head->parameters;
        const auto* n=transform_name(alias.type);
        if(!n||n->global||n->dependent_qualifier)return false;
        if(generator&&end) {
            if(n->typename_keyword||n->components.size!=1||!sequence_id(n->last(),sequence_.list,2)||
               !element_lookup(c->scope,sequence_.owner,sequence_.list->name,n->location))return false;
            const auto& args=n->last().arguments;
            const auto* f=sequence_form(type,sequence_.list,n->last().location);
            if(!f||!selector_written_type_arg(args[0],p[0]->name)||!sequence_value(args[1],p[2]->name,true)||
               !same_type(f->arguments[0],p[0]->type)||!sequence_pack(f->arguments[1],1,p[2]))return false;
            sequence_.last=c;sequence_.last_loc=n->last().location;
            sequence_.result=alias.name;return true;
        }
        if(!n->typename_keyword||n->components.size!=2||n->last().identifier!=sequence_.result||
           n->last().kind!=NameComponentKind::Identifier||n->last().template_keyword||n->last().has_arguments||
           alias.name!=sequence_.result||!sequence_id(n->components[0],sequence_.generator,generator?5:3))return false;
        const auto& id=n->components[0];
        const auto& args=id.arguments;
        const auto* form=sequence_qualified(type,sequence_.result);
        const auto* f=sequence_form(form,sequence_.generator,id.location,!generator);
        if(generator){sequence_.step=c;sequence_.step_loc=id.location;}
        else {sequence_.valid=c;sequence_.root_loc=id.location;}
        if(!f||!selector_written_type_arg(args[0],p[0]->name)||!same_type(f->arguments[0],p[0]->type)||
           args[2].type||args[2].pack||!sequence_compare(args[2].expression,p[1]->name,TokenKind::OP_EQ,generator?"1":"0")||
           !sequence_placeholder(f->arguments[2],args[2].expression,c->scope))return false;
        if(!generator)return sequence_value(args[1],p[1]->name)&&value_parameter_identity(f->arguments[1],p[1])&&
            sequence_pack(f->arguments[3],0,nullptr);
        if(!sequence_pack(f->arguments[3],2,p[2])||!sequence_value(args[4],p[2]->name,true))return false;
        for(unsigned i:{1u,3u}) {
            const auto* actual=i==1?f->arguments[1]:f->arguments[3]->params[0];
            if(args[i].type||args[i].pack||!sequence_compare(args[i].expression,p[1]->name,TokenKind::OP_MINUS,"1")||
               !sequence_placeholder(actual,args[i].expression,c->scope))return false;
        }
        return true;
    }
    bool sequence_partial(const TemplateDecl& td,const Scope* owner,const ClassSpecifier& w,bool generator,bool positive) {
        if(w.members.size!=1||!w.members[0]||w.has_base_clause||!w.name)return false;
        const auto* c=shape_skeleton(td,owner,&w);
        const auto* f=c?c->templ:nullptr;
        const auto* primary=generator?sequence_.generator:sequence_.bound;
        if(!f||f->pattern!=primary||owner!=primary->owner||!f->arguments||
           f->argument_count!=(generator?4u:3u)||!sequence_id(w.name->last(),primary,f->argument_count)||
           !sequence_head(td,f->head,owner,true,true,false,generator))return false;
        const auto* p=f->head->parameters;
        const auto& a=w.name->last().arguments;
        const auto* flag=f->arguments[2];
        if(!selector_written_type_arg(a[0],p[0]->name)||!same_type(f->arguments[0],p[0]->type)||
           !sequence_value(a[1],p[1]->name)||!value_parameter_identity(f->arguments[1],p[1])||
           a[2].pack||a[2].type||!inert_bool_literal(a[2].expression,positive)||
           !checked_type(flag)||flag->kind!=TypeKind::Value||flag->bound!=unsigned(positive)||
           !scalar(flag->element)||flag->element->fundamental!=FundamentalType::Bool||
           (generator&&(!sequence_value(a[3],p[2]->name,true)||!sequence_pack(f->arguments[3],1,p[2]))))return false;
        if(!generator&&!positive) {
            if(!sequence_limit(shape_assertion(w.members[0]),p[1]->name))return false;
        }else if(w.members[0]->kind!=DeclKind::Alias||
                 !sequence_partial_result(static_cast<const AliasDecl&>(*w.members[0]),c,generator,positive))return false;
        return type_only_patterns_.insert(c).second;
    }
    bool sequence_size_argument(const TemplateArgument& arg,const Scope* scope) {
        return !arg.pack&&!arg.expression&&arg.type&&
            sequence_size(transform_name(arg.type),sequence_.size,scope,sequence_.owner);
    }
    bool sequence_make(const AliasTemplateEntity* alias,const Name* n) {
        const auto* h=alias->head;
        const auto* p=h->parameters;
        const auto* scope=p[0]->owner;
        if(!n->typename_keyword||n->components.size!=3||n->last().identifier!=sequence_.result||
           n->last().kind!=NameComponentKind::Identifier||n->last().template_keyword||n->last().has_arguments||
           direct_child_namespace(sequence_.owner,n->components[0])!=sequence_.bound->owner||
           graph_.names.find(scope,n->components[0].identifier)||!sequence_id(n->components[1],sequence_.bound,3))
            return false;
        const auto& id=n->components[1];
        const auto& args=id.arguments;
        const auto* form=sequence_qualified(alias->type,sequence_.result);
        const auto* f=sequence_form(form,sequence_.bound,id.location);
        if(!f||!selector_written_type_arg(args[0],p[0]->name)||!same_type(p[0]->type,f->arguments[0])||
           !sequence_value(args[1],p[1]->name)||!value_parameter_identity(f->arguments[1],p[1])||
           args[2].pack||args[2].type||!sequence_limit(args[2].expression,p[1]->name))return false;
        sequence_.condition=sequence_placeholder(f->arguments[2],args[2].expression,scope);
        sequence_.make=alias;
        return sequence_.condition;
    }
    bool sequence_substitution(const AliasTemplateEntity* alias,const Name* n,bool pack) {
        const auto* p=alias->head->parameters[0];
        const auto* prev=pack?sequence_.count:sequence_.make;
        if(!prev||n->typename_keyword||n->components.size!=1||!sequence_id(n->last(),prev,pack?1u:2u)||
           graph_.names.find(p->owner,prev->name))return false;
        const auto* form=sequence_qualified(alias->type,sequence_.result);
        const auto* f=sequence_form(form,sequence_.bound,0);
        if(!f||!same_type(f->arguments[0],sequence_.size))return false;
        const auto& a=n->last().arguments;
        if(pack) {
            if(a[0].pack||a[0].type||!a[0].expression||a[0].expression->kind!=ExprKind::SizeofPack||
               static_cast<const SizeofPackExpr*>(a[0].expression)->pack!=p->name||
               !sequence_placeholder(f->arguments[1],a[0].expression,p->owner))return false;
        }else {
            if(!sequence_size_argument(a[0],p->owner)||!sequence_value(a[1],p->name)||
               !value_parameter_identity(f->arguments[1],p))return false;
            sequence_.count=alias;
        }
        const auto* arg=f->arguments[2];
        if(!checked_type(arg)||arg->kind!=TypeKind::TemplateParameter||!arg->entity||
           arg->entity->kind!=EntityKind::TemplateParameter)return false;
        const auto* v=static_cast<const TemplateParameterEntity*>(arg->entity);
        const auto* pending=v->pending;
        const auto* original=sequence_.condition;
        const auto* args=pending?pending->arguments:nullptr;
        return pending&&pending->placeholder==original&&!pending->earlier&&!pending->whole_index&&
            pending->depth==original->depth&&v->expression==original->expression&&v->expression_scope==original->expression_scope&&
            checked_type(args)&&args->kind==TypeKind::Pack&&args->param_count==2&&args->params&&
            same_type(args->params[0],f->arguments[0])&&same_type(args->params[1],f->arguments[1]);
    }
    bool sequence_alias(const TemplateDecl& td,const Scope* owner,const AliasDecl& d) {
        const auto* b=d.declared;
        if(owner!=sequence_.owner||!d.name||d.attributes||!b||b->name!=d.name||b->declared_in!=owner||
           b->introduced_by_using||b->aligned_alias||b->kind!=BindingKind::TypeAlias||!b->entity||
           b->entity->owner!=owner||b->entity->kind!=EntityKind::AliasTemplate||!same_type(b->entity->type,b->type))return false;
        const auto* e=graph_.names.find(owner,d.name);
        const auto* alias=static_cast<const AliasTemplateEntity*>(b->entity);
        const auto* h=alias->head;
        const auto* n=transform_name(d.type);
        const auto phase=sequence_.phase;
        const bool used=phase==Sequence::Make||phase==Sequence::Count;
        if(!e||e->type!=b||e->value||!n||n->global||n->dependent_qualifier||!h||!h->count||
           !isolated_at(owner,b->ordinal)||
           h->alias_requests<unsigned(used)||!h->parameters||!h->parameters[0]||
           !NativeStrictTemplateAudit::unconstrained(analyzer_,h))return false;
        if(!sequence_.requests.emplace(alias,unsigned(used)).second)return false;
        if(phase==Sequence::Pack) {
            sequence_.pack=alias;
            const auto* scope=h->parameters[0]->owner;
            return h->count==1&&td.parameters->parameters.size==1&&h->trailing_pack==0&&scope&&scope->parent==owner&&
                shape_named_pack(td,h,scope,0)&&sequence_substitution(alias,n,true);
        }
        if(!sequence_head(td,h,owner,phase==Sequence::Make,used,false,!used))return false;
        if(phase==Sequence::Make)return sequence_make(alias,n);
        if(phase==Sequence::Count)return sequence_substitution(alias,n,false);
        sequence_.index=alias;
        const auto* p=h->parameters[0];
        if(n->typename_keyword||n->components.size!=1||!sequence_id(n->last(),sequence_.list,2)||
           graph_.names.find(p->owner,sequence_.list->name))return false;
        const auto& a=n->last().arguments;
        const auto* f=sequence_form(alias->type,sequence_.list,n->last().location);
        return f&&sequence_size_argument(a[0],p->owner)&&same_type(f->arguments[0],sequence_.size)&&
            sequence_value(a[1],p->name,true)&&sequence_pack(f->arguments[1],1,p);
    }
    bool sequence_declaration(const TemplateDecl& td,const Scope* owner) {
        if(summaries_||unexpected_enrolled_||expected_provider_witness_||allocation_role_||analyzer_.c_source()||
           !owner||owner->kind!=ScopeKind::Namespace||td.kind!=DeclKind::Template||
           TemplateConstraint(td)||!td.parameters||!td.declaration||td.parameters->parameters.empty()||
           td.parameters->parameters.size>4)return false;
        if(sequence_.phase==Sequence::Complete)
            return td.declaration->kind==DeclKind::Alias&&
                sequence_projection(td,owner,static_cast<const AliasDecl&>(*td.declaration));
        const auto phase=sequence_.phase;
        if(phase==Sequence::Index||phase>=Sequence::Make) {
            if(td.declaration->kind!=DeclKind::Alias||
               !sequence_alias(td,owner,static_cast<const AliasDecl&>(*td.declaration)))return false;
        }else {
            if(td.declaration->kind!=DeclKind::Class)return false;
            const auto& spec=static_cast<const ClassDecl&>(*td.declaration).specifier;
            if(phase==Sequence::Generator||phase==Sequence::Bound) {
                if(spec.kind!=DeclSpecKind::Elaborated||!sequence_forward(td,owner,spec,phase==Sequence::Generator))
                    return false;
            }else {
                if(spec.kind!=DeclSpecKind::Class||!spec.class_specifier)return false;
                const auto& w=*spec.class_specifier;
                if(phase==Sequence::Initial) {
                    if(!sequence_list(td,owner,w))return false;
                }else if(!sequence_partial(td,owner,w,phase==Sequence::End||phase==Sequence::Step,
                                            phase==Sequence::End||phase==Sequence::Valid))return false;
            }
        }
        sequence_.phase=static_cast<Sequence::Phase>(phase+1);
        ++out_.lookup_identity_checks;
        return true;
    }
#include "sema/native_strict_sequence_use.inc"
    bool sequence_primary(const ClassEntity* c) const {
        return c&&(c==sequence_.list||c==sequence_.generator||c==sequence_.bound);
    }
    bool sequence_instance(const SpecializationKey& key,const Entity* e) {
        if(key.primary->kind!=EntityKind::Class||!sequence_primary(static_cast<const ClassEntity*>(key.primary)))return true;
        if(!e||e->kind!=EntityKind::Class||!key.arguments)return false;
        const auto* c=static_cast<const ClassEntity*>(e);
        const auto it=sequence_.expected.find(c);
        if(it==sequence_.expected.end())return sequence_stage(key,c);
        const auto* f=c->templ;
        if(!f||f->pattern!=key.primary)return false;
        const auto route=sequence_.produced.find(c);
        if(route!=sequence_.produced.end()&&f->dependent_repeats!=unsigned(route->second==3u))return false;
        const bool compact=key.count==3&&f->argument_count==4;
        const bool empty_result=route!=sequence_.produced.end()&&(route->second&2u)&&
            key.count==1&&f->argument_count==2&&f->arguments[1]->param_count==0;
        const unsigned bit=key.count==f->argument_count?1u:(compact||empty_result)?2u:0u;
        if(!(it->second&bit))return false;
        for(unsigned i=0;i<key.count;++i)if(!same_type(key.arguments[i],f->arguments[i]))return false;
        it->second&=~bit;
        if(!it->second)sequence_.expected.erase(c);
        return true;
    }
