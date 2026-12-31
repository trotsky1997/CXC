// SPDX-License-Identifier: Apache-2.0
// Every range operation has a constrained forwarding range as its
// first parameter. Check the projection and comparison defaults against
// their actual class declarations without substituting any operation.
    using Algorithm=AlgorithmDispatch;
    struct RangeOperation {
        const ClassEntity* c;
        const FunctionEntity* f;
        const TemplateHead* head;
        const Scope* block;
        unsigned phase;
        const Identifier* names[4]={};
        const Identifier *lambda=nullptr,*end=nullptr,*input=nullptr;
        bool transform() const {return phase==Algorithm::Transform;}
        unsigned index() const {return phase>=Algorithm::Sort?phase-Algorithm::Sort+6:phase-Algorithm::Find;}
        unsigned count() const {return phase==Algorithm::Reverse?1:transform()?4:3;}
        const Identifier* projection() const {return names[count()-1];}
    };
    bool algorithm_project_default(const RangeOperation& op,const TypeId* arg,bool compare) {
        const auto* n=invocation_name(arg);
        const auto* scope=op.f->template_parameters;
        const auto limit=op.head->ordinal;
        if(!compare)return expected_param_name(n,alg_.identity->name)&&
            element_lookup(scope,access_.detail,alg_.identity->name,n->location,limit);
        if(!n||n->components.size!=4||!invoke_component(n->last(),0))return false;
        const auto* top=invoke_namespace(graph_.global,n->components[0],limit);
        const auto* ns=top?invoke_namespace(top,n->components[1],limit):nullptr;
        const auto* origin=ns?invoke_namespace(ns,n->components[2],limit):nullptr;
        if(!origin||!element_namespace(scope,n,origin,3,1,limit))return false;
        const auto* e=graph_.names.find(origin,n->last().identifier);
        const auto* tag=e?e->tag:nullptr;
        if(!tag||e->value||e->type!=tag||!tag->entity||tag->entity->kind!=EntityKind::Class||
           tag->declared_in!=origin||tag->introduced_by_using||tag->ordinal>=limit)return false;
        const auto* cls=static_cast<const ClassEntity*>(tag->entity);
        if(!type_only_patterns_.contains(cls)||!cls->scope||cls->owner!=origin)return false;
        const auto* found=graph_.names.find(cls->scope,op.f->name);
        const auto* b=found&&found->functions&&!found->functions->next?found->functions->binding:nullptr;
        const auto* f=function(b);
        if(!f||!range_.selected(f)||!f->is_operator||!f->body||!f->body->body||
           f->body->body->items.size!=1)return false;
        return iterator_binary(inert_return(f->body->body->items[0]),TokenKind::OP_LT)!=nullptr;
    }
    bool algorithm_mutable(const RangeOperation& op,const Expr* condition) {
        const auto* e=record_negated(bare(condition));
        const auto* t=endpoint_type(e);
        const auto* p=op.head->parameters[0];
        if(!endpoint_type_use(endpoint_inner(t),access_.types[2],p)||
           !element_lookup(p->owner,access_.owner,access_.types[2]->name,condition->location,op.head->ordinal))return false;
        const auto* inner=access_.placeholders[2];
        if(op.phase==Algorithm::Sort) {
            alg_.value=access_strip(t,p->owner,inner,RangeStrip::Reference);
            if(!alg_.value||alg_.value->kind!=TypeKind::TemplateParameter||!alg_.value->entity||
               alg_.value->entity->kind!=EntityKind::TemplateParameter)return false;
            const auto* q=static_cast<const TemplateParameterEntity*>(alg_.value->entity)->qualifier;
            const auto* c=q&&q->kind==TypeKind::Class?ClassOf(q):nullptr;
            if(!c||!c->templ||!c->templ->pattern)return false;
            alg_.strip=c->templ->pattern;
        }else {
            const auto* n=transform_name(t);
            const auto* b=comparison_binding(n,p->owner,false,1);
            if(!b||!b->introduced_by_using||!(b=shape_import(b))||b->entity->kind!=EntityKind::AliasTemplate||
               !alg_.strip||transform_named_alias(n,b->declared_in)!=alg_.strip||
               !same_type(NativeStrictTemplateAudit::existing_alias(analyzer_,
                   static_cast<const AliasTemplateEntity*>(b->entity),inner),alg_.value))return false;
        }
        return access_check(e,p->owner,RangeTest::Const,alg_.value,nullptr,op.phase==Algorithm::Reverse);
    }
    bool algorithm_first_head(const RangeOperation& op,const TemplateParameter* w,const ConstraintPredicate* q) {
        const auto* h=op.head;
        const auto* p=h->parameters[0];
        const auto* n=q->type_constraints[0].name;
        const auto* c=op.phase==Algorithm::Sort?access_.rules[7]:
            op.phase==Algorithm::Reverse?access_.rules[6]:alg_.readable;
        if(!p||!w||!c||q->type_constraints[0].index||w->kind!=TemplateParameterKind::ConstrainedType||
           w->specifiers.size!=1||w->specifiers[0].kind!=DeclSpecKind::Name||w->specifiers[0].name!=n||
           w->default_type||w->default_value||w->pack||w->parameters||w->declarator||!w->name||
           p->name!=w->name||p->index||p->owner!=q->parameters||p->non_type||p->pack||p->template_template||
           !p->canonical||p->canonical->canonical!=p->canonical||!same_type(p->canonical->type,p->type)||
           p->type->kind!=TypeKind::TemplateParameter||p->type->cv||(h->defaults&&h->defaults[0])||
           (h->default_values&&h->default_values[0])||!expected_param_name(n,c->name)||
           !element_lookup(p->owner,c->owner,c->name,n->location,h->ordinal)||local_concept(c->owner,c->name)!=c)
            return false;
        const auto* e=graph_.names.find(p->owner,p->name);
        return e&&e->type&&e->type->entity==p&&e->type->declared_in==p->owner&&same_type(e->type->type,p->type);
    }
    static bool algorithm_has_default(const RangeOperation& op,unsigned i) {
        return i&&((i+1==op.count())||(op.phase==Algorithm::Sort&&i==1));
    }
    bool algorithm_template(const RangeOperation& op,const TemplateDecl& t) {
        const auto* f=op.f;
        const auto* h=op.head;
        const auto* scope=f->template_parameters;
        const auto* constraint=TemplateConstraint(t);
        const bool mutable_range=op.phase==Algorithm::Sort||op.phase==Algorithm::Reverse;
        const ConstraintPredicate* q=nullptr;
        if(!h||!h->parameters||h->count!=op.count()||!h->ordinal||h->trailing_pack!=h->count||
           !scope||scope->parent!=op.c->scope||scope->directives||!t.parameters||
           t.parameters->parameters.size!=h->count||bool(constraint)!=mutable_range||
           !NativeStrictTemplateAudit::constraint(analyzer_,f,q)||!q||q->head!=h||q->parameters!=scope||
           q->definition!=constraint||q->type_constraint_count!=1||!q->type_constraints||
           q->normalized||q->normalization_state!=FactState::NotStarted||q->this_type||q->trailing||q->prototype||
           !algorithm_first_head(op,t.parameters->parameters[0],q)||!concepts_.identities.insert(q).second)return false;
        if(constraint&&!algorithm_mutable(op,constraint))return false;
        for(unsigned i=1;i<h->count;++i) {
            const auto* w=t.parameters->parameters[i];
            const auto* p=h->parameters[i];
            const auto* def=h->defaults?h->defaults[i]:nullptr;
            if(!w||!p||p->owner!=scope||w->default_type!=def||bool(def)!=algorithm_has_default(op,i)||
               (def&&!algorithm_project_default(op,def,i==1)))return false;
            auto plain=*w;
            plain.default_type=nullptr;
            if(!selector_type_head(&plain,p,scope,i,false,nullptr,h->default_values?h->default_values[i]:nullptr))
                return false;
        }
        return true;
    }
    static bool algorithm_empty_default(const Expr* expr) {
        const auto* list=expr&&expr->kind==ExprKind::BracedInit?static_cast<const BracedInitList*>(expr):nullptr;
        return list&&list->elements.empty()&&!list->trailing_comma&&!list->designators&&!list->has_c_designators&&
            list->c_designators.empty()&&!list->union_member&&!list->result_source;
    }
    bool algorithm_args(RangeOperation& op) {
        const auto* f=op.f;
        const auto* b=f->scope->bindings;
        const bool defaults=op.count()>1;
        if(f->type->param_count!=op.count()||bool(f->default_arguments)!=defaults||
           f->parameters->has_defaults!=defaults)return false;
        for(unsigned i=0;i<op.count();++i,b=b->next) {
            const auto* p=f->parameters->parameters[i];
            const auto* t=f->type->params[i];
            const auto* target=op.head->parameters[i];
            const bool ref=(op.phase==Algorithm::Find||op.phase==Algorithm::Count)&&i==1;
            if(!p||!b||p->explicit_object||!p->declarator||p->specifiers.size!=1+unsigned(ref)||
               (ref&&!search_word(p->specifiers[0],TokenKind::KW_CONST))||!view_named(p->specifiers[ref],target->name)||
               !expected_param_name(p->declarator->name,b->name)||!b->dependent||!exchange_parameter(f->scope,b,b->name,t)||
               !checked_type(t)||graph_.names.find(f->template_parameters,b->name))return false;
            const auto* arg=p->default_argument;
            if(algorithm_has_default(op,i)) {
                if(!arg||arg->kind!=InitializerKind::Assign||!arg->arguments.empty()||
                   f->default_arguments[i]!=arg->expression||!algorithm_empty_default(arg->expression))return false;
            }else if(arg||(defaults&&f->default_arguments[i]))return false;
            if(!i||ref) {
                if(!cast_reference_declarator(p->declarator,i?TokenKind::OP_AMP:TokenKind::OP_LAND,false,false)||
                   t->kind!=(i?TypeKind::LValueReference:TypeKind::RValueReference)||t->cv||!checked_type(t->element)||
                   t->element->cv!=(ref?kConst:0)||!same_type(t->element->unqualified,target->type))return false;
            }else if(!iterator_name(p->declarator,false)||!same_type(t,target->type))return false;
            op.names[i]=b->name;
        }
        return !b;
    }
    bool algorithm_operator(const ClassDecl& d,const TemplateDecl* outer) {
        const auto* w=d.specifier.class_specifier;
        const auto* c=outer?algorithm_test(*outer,w):algorithm_callable(w,1);
        if(!c||!w->members[0]||!IsTemplateDeclaration(w->members[0]->kind))return false;
        const auto& t=static_cast<const TemplateDecl&>(*w->members[0]);
        if(!t.declaration||t.declaration->kind!=DeclKind::Function)return false;
        const auto& def=static_cast<const FunctionDecl&>(*t.declaration);
        if(!algorithm_method(def,c))return false;
        const auto* f=function(def.declared);
        RangeOperation op{c,f,HeadOf(f),f->scope->children,alg_.next};
        if(!algorithm_template(op,t)||!algorithm_args(op)||f->nothrow||f->exception_spec||
           !isolated_at(c->owner,f->definition_ordinal)||(outer?!algorithm_branch_scopes(op.block):bool(op.block->children)))return false;
        if(outer) {
            if(!search_word(def.specifiers[1],TokenKind::KW_BOOL)||!pair_bool(f->type->element))return false;
            alg_.quantifier=f;
        }else {
            if(!search_word(def.specifiers[1],TokenKind::KW_AUTO)||f->type->element!=analyzer_.auto_placeholder())
                return false;
            alg_.objects[op.index()]=c;
        }
        if(!algorithm_body(op))return false;
        ++alg_.next;
        ++out_.lookup_identity_checks;
        return true;
    }
