// SPDX-License-Identifier: Apache-2.0
// An aggregate conversion from a bounded array is admissible as a
// declaration only. Check both the collector and the indexed expansion.
// A parameter pack is not range evidence. No invocation is executable.
    struct ExtentConversion { const ClassEntity* record=nullptr;bool helper=false,move=false; };
    std::unordered_map<const FunctionEntity*,ExtentConversion> extent_conversions_;
    // Array placeholders can be interned across the two declarations.
    // Bind the first use to the actual written bound and lexical scope.
    std::unordered_set<const TemplateParameterEntity*> extent_bounds_;
    const Identifier* extent_source(const FunctionEntity* f,const TemplateHead* h,bool move) {
        const auto* arg=f->parameters->parameters[0];
        const auto* d=arg?arg->declarator:nullptr;
        const auto* p=h->parameters;
        if(!d||d->name||d->attributes||d->abstract||d->pack!=PackPosition::None||!d->pointers.empty()||
           d->c_prototype_star||d->c_nested_type_attributes||d->suffixes.size!=1||
           !cast_reference_declarator(d->nested,move?TokenKind::OP_LAND:TokenKind::OP_AMP,false,false)||
           arg->default_argument||arg->explicit_object||arg->specifiers.size!=1||
           arg->specifiers[0].kind!=DeclSpecKind::Name||!expected_param_name(arg->specifiers[0].name,p[0]->name))
            return nullptr;
        const auto& s=d->suffixes[0];
        const auto* id=d->nested->name->last().identifier;
        const auto* type=f->type->params[0];
        const auto* b=f->scope->bindings;
        if(s.kind!=DeclaratorSuffixKind::Array||s.array_star||s.array_static||s.array_cv||
           !unqualified_id(s.bound,p[1]->name)||!exchange_parameter(f->scope,b,id,type)||
           !b->dependent||graph_.names.find(f->template_parameters,id)||!checked_type(type)||type->cv||
           type->kind!=(move?TypeKind::RValueReference:TypeKind::LValueReference))return nullptr;
        const auto* a=type->element;
        if(!checked_type(a)||a->kind!=TypeKind::Array||a->cv||a->runtime_array()||a->has_array_bound()||
           a->c_variably_modified||!same_type(a->element,p[0]->type)||!checked_type(a->owner)||
           a->owner->kind!=TypeKind::TemplateParameter||!a->owner->entity||
           a->owner->entity->kind!=EntityKind::TemplateParameter)return nullptr;
        const auto* slot=static_cast<const TemplateParameterEntity*>(a->owner->entity);
        if(slot->named!=p[1]->canonical||slot->pending||!slot->expression||
           (extent_bounds_.insert(slot).second&&
            (slot->expression!=s.bound||slot->expression_scope!=f->template_parameters)))return nullptr;
        return id;
    }
    const Binding* extent_provider(const Name* n,const Scope* lexical,unsigned limit,unsigned count,bool value=false) {
        const auto* target=sequence_.owner;
        if(!n||n->global||n->typename_keyword||n->dependent_qualifier||n->components.size!=1||
           !invoke_component(n->last(),count)||!isolated_at(target,limit)||
           !element_lookup(lexical,target,n->last().identifier,n->location,limit))return nullptr;
        const auto* e=graph_.names.find(target,n->last().identifier);
        const auto* b=e?(value?e->value:e->type):nullptr;
        return b&&b->entity&&b->declared_in==target&&b->name==n->last().identifier&&b->entity->name==b->name&&
            !(value?e->type:e->value)&&b->ordinal&&b->ordinal<limit&&!b->invisible?b:nullptr;
    }
    const Binding* extent_cv(const TemplateArgument& a,const Scope* scope,unsigned limit,const Identifier* type) {
        if(a.pack||a.expression||!a.type)return nullptr;
        const auto* n=transform_name(a.type);
        const auto* b=extent_provider(n,scope,limit,1);
        if(!b||b->kind!=BindingKind::TypeAlias||b->entity->kind!=EntityKind::AliasTemplate||
           !selector_written_type_arg(n->last().arguments[0],type))return nullptr;
        if(b->introduced_by_using)b=shape_import(b);
        const auto it=transform_forward_aliases_.find(b);
        if(it==transform_forward_aliases_.end())return nullptr;
        const auto cv=cv_compositions_.find(it->second);
        return cv!=cv_compositions_.end()&&!cv->second.ref_first?b:nullptr;
    }
    static bool extent_list(const BracedInitList* e,unsigned count) {
        return e&&!e->facts&&e->elements.size==count&&!e->designators&&!e->has_c_designators&&
            e->c_designators.empty()&&!e->union_member&&!e->result_source;
    }
    static const FunctionalCastExpr* extent_cast(const Expr* expr,unsigned count) {
        if(!expr||expr->facts||expr->kind!=ExprKind::FunctionalCast)return nullptr;
        const auto* e=static_cast<const FunctionalCastExpr*>(expr);
        return !e->compound_type&&!e->compound_storage&&!e->compound_static&&!e->compound_static_copy&&
            e->type.size==1&&e->type[0].kind==DeclSpecKind::Name&&e->arguments.empty()&&
            !e->aggregate&&extent_list(e->braced,count)?e:nullptr;
    }
#include "sema/native_strict_extent_formations.inc"
#include "sema/native_strict_extent_unpack.inc"
#include "sema/native_strict_extent_collect.inc"
    bool extent_conversion(const TemplateDecl& t,const FunctionDecl& d,const FunctionEntity* f,const TemplateHead* h) {
        const auto* fn=d.declarator;
        const bool pack=h->count==3;
        if((!pack&&h->count!=2)||f->is_operator||f->default_arguments||f->demand_mark||f->nothrow||
           f->exception_spec||f->noexcept_pending||f->contracts||f->explicit_object||f->is_explicit||
           !f->definition_ordinal||f->definition_ordinal!=d.declared->ordinal||!binding_identity(d.declared)||
           d.attributes||d.specifiers.size!=2||d.specifiers[0].kind!=DeclSpecKind::Keyword||
           d.specifiers[0].keyword!=TokenKind::KW_CONSTEXPR||d.specifiers[1].kind!=DeclSpecKind::Keyword||
           d.specifiers[1].keyword!=TokenKind::KW_AUTO||!iterator_name(fn,true)||!expected_param_name(fn->name,f->name)||
           !sequence_parameters(t,h,f->owner,1,true,false,pack,pack?IndexKind::Enclosed:IndexKind::Sequence)||
           h->parameters[0]->owner!=f->template_parameters||h->argument_defaults)return false;
        const auto* type=f->type;
        const auto& suffix=fn->suffixes[0];
        if(!same_type(type,f->signature)||!checked_type(type)||type->kind!=TypeKind::Function||type->cv||
           type->function_cv||type->variadic||type->param_count!=1u+pack||f->scope->directives||
           suffix.kind!=DeclaratorSuffixKind::Function||!suffix.qualifiers.empty()||!f->parameters||
           f->parameters!=suffix.parameters||f->parameters->parameters.size!=1u+pack||
           f->parameters->ellipsis||f->parameters->has_defaults)return false;
        const auto* block=f->scope->children;
        if(!block||block->kind!=ScopeKind::Block||block->parent!=f->scope||block->directives||block->bindings||
           block->children||block->next_sibling||f->body!=&d.body||!d.body.body||d.body.body->items.size!=1||
           d.body.ctor_initializer||d.body.try_block||d.body.reserved_call||
           d.body.body->function_body_syntax!=kOrdinaryReturn)return false;
        ExtentConversion x{nullptr,pack,!pack&&type->params[0]->kind==TypeKind::RValueReference};
        const auto* id=extent_source(f,h,x.move);
        const auto* e=inert_return(d.body.body->items[0]);
        const ConstraintPredicate* predicate=nullptr;
        if(!id||!e||!NativeStrictTemplateAudit::constraint(analyzer_,f,predicate))return false;
        if(pack) {
            if(predicate||TemplateConstraint(t)||!NativeStrictTemplateAudit::unconstrained(analyzer_,h)||
               !extent_unpack(f,h,e,id,x))return false;
        }else if(f->owner!=sequence_.owner||f->scope->bindings->next||
                 !extent_collect(f,h,e,id,x,TemplateConstraint(t),predicate))return false;
        const auto* entry=graph_.names.find(f->owner,f->name);
        bool present=false;
        for(auto* i=entry?entry->functions:nullptr;i;i=i->next) {
            const auto* b=i->binding;
            if(!step(d.location)||!b||!b->ordinal||b->declared_in!=f->owner||b->introduced_by_using||
               b->hidden||b->invisible||!binding_identity(b))return false;
            if(b==d.declared) {
                if(present)return false;
                present=true;
            }else {
                if(pack||b->ordinal==f->definition_ordinal)return false;
                if(b->ordinal>f->definition_ordinal)continue;
                const auto it=extent_conversions_.find(function(b));
                if(it==extent_conversions_.end()||it->second.helper||it->second.move==x.move||
                   it->second.record!=x.record)return false;
            }
        }
        ++out_.lookup_identity_checks;
        return present&&extent_conversions_.emplace(f,x).second;
    }
