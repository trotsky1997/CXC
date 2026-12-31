// SPDX-License-Identifier: Apache-2.0
// The checked lvalue projection is one static index assertion followed by
// a subscript of the only parameter. An rvalue projection must qualify
// both the prior lvalue operation and the imported move transformation.
    struct ExtentAccess {
        const ClassEntity* record;
        bool cv,rvalue;
    };
    std::unordered_map<const FunctionEntity*,ExtentAccess> extent_accesses_;
#include "sema/native_strict_extent_conversion.inc"
    bool extent_access_demand(const FunctionEntity* f) const {
        if(f&&!extent_conversions_.empty()&&(extent_conversions_.contains(f)||
           extent_conversions_.contains(f->primary)||extent_conversions_.contains(PatternOf(f))))return true;
        return f&&!extent_accesses_.empty()&&(extent_accesses_.contains(f)||
            extent_accesses_.contains(f->primary)||extent_accesses_.contains(PatternOf(f)));
    }
    bool extent_access_selected(const Entity* e) const {
        return e&&e->kind==EntityKind::Function&&extent_access_demand(static_cast<const FunctionEntity*>(e));
    }
    bool extent_access_overloads(const FunctionDecl& d,const FunctionEntity* f,const ExtentAccess& access) {
        const auto* entry=graph_.names.find(f->owner,f->name);
        bool present=false,source=false;
        for(const auto* node=entry?entry->functions:nullptr;node;node=node->next) {
            const auto* b=node->binding;
            if(!step(d.location)||!b||!b->ordinal||b->ordinal>graph_.bindings||b->declared_in!=f->owner)return false;
            if(b->ordinal>f->definition_ordinal)continue;
            const auto* other=function(b);
            if(other==f) {
                if(present||b!=d.declared)return false;
                present=true;
                continue;
            }
            const auto it=extent_accesses_.find(other);
            if(!other||it==extent_accesses_.end()||other->owner!=f->owner||other->name!=f->name||
               other->definition_ordinal!=b->ordinal||it->second.record!=access.record||
               b->introduced_by_using||b->hidden||b->invisible||!binding_identity(b))return false;
            if(it->second.cv==access.cv) {
                if(it->second.rvalue==access.rvalue)return false;
                if(!it->second.rvalue)source=true;
            }
        }
        return present&&(!access.rvalue||source);
    }
    bool extent_forward_access(const FunctionEntity* f,const Scope* block,const Expr* e,
                               const Identifier* param,const Identifier* index) {
        if(!e||e->kind!=ExprKind::Call||e->facts)return false;
        const auto& outer=static_cast<const CallExpr&>(*e);
        if(outer.arguments.size!=1||!imported_move(outer.callee,f->owner,block,f->definition_ordinal))return false;
        const auto* inner=outer.arguments[0];
        if(!inner||inner->kind!=ExprKind::Call||inner->facts)return false;
        const auto& call=static_cast<const CallExpr&>(*inner);
        const auto* callee=call.callee;
        const auto* n=callee&&!callee->facts&&!callee->adl_only?expected_id(callee):nullptr;
        return element_namespace(block,n,f->owner,1,1,f->definition_ordinal)&&invoke_component(n->last(),1)&&
            n->last().identifier==f->name&&sequence_value(n->last().arguments[0],index)&&
            call.arguments.size==1&&iterator_id(call.arguments[0],param);
    }
    bool extent_access_body(const FunctionDecl& d,const FunctionEntity* f,const TemplateHead* h,
                            const ExtentAccess& access,const Identifier* param) {
        const auto* block=f->scope->children;
        if(!block||block->kind!=ScopeKind::Block||block->parent!=f->scope||block->directives||
           block->bindings||block->children||block->next_sibling||!extent_access_overloads(d,f,access))return false;
        const auto& body=d.body;
        if(f->body!=&body||!body.body||body.ctor_initializer||body.try_block||body.reserved_call||
           body.body->function_body_syntax!=kOrdinaryReturn)return false;
        const auto& rows=body.body->items;
        const auto* index=h->parameters[0]->name;
        if(access.rvalue)return rows.size==1&&extent_forward_access(f,block,inert_return(rows[0]),param,index);
        return rows.size==2&&extent_assertion(iterator_declaration(rows[0],DeclKind::StaticAssert),index,h->parameters[2]->name)&&
            extent_operand_at(inert_return(rows[1]),param,index);
    }
    bool extent_access(const TemplateDecl& t,const FunctionDecl& d,const FunctionEntity* f,const TemplateHead* h) {
        const ConstraintPredicate* predicate=nullptr;
        if(!NativeStrictTemplateAudit::constraint(analyzer_,f,predicate)||predicate)return false;
        if(f->is_operator||f->default_arguments||f->demand_mark||!f->nothrow||!f->exception_spec||f->noexcept_pending||
           f->contracts||f->explicit_object||f->is_explicit||!f->definition_ordinal||
           f->definition_ordinal!=d.declared->ordinal||!binding_identity(d.declared)||d.attributes||
           !sequence_head(t,h,f->owner,1,true,false,false,IndexKind::Indexed)||
           h->parameters[0]->owner!=f->template_parameters||h->argument_defaults)return false;
        const auto* type=f->type;
        if(!same_type(f->signature,type)||!checked_type(type)||type->kind!=TypeKind::Function||type->cv||
           type->function_cv||type->variadic||type->param_count!=1||!type->params||
           !checked_type(type->element)||!reference(type->element)||type->element->cv)return false;
        const auto* arg=type->params[0];
        const auto* result=type->element->element;
        const bool move=type->element->kind==TypeKind::RValueReference;
        const auto ref=move?TokenKind::OP_LAND:TokenKind::OP_AMP;
        const auto* p=h->parameters;
        if(!checked_type(arg)||arg->kind!=type->element->kind||arg->cv||!checked_type(arg->element)||
           arg->element->kind!=TypeKind::Class||!checked_type(result)||(result->cv&~kConst)||
           !same_type(result->unqualified,p[1]->type)||result->cv!=arg->element->cv)return false;
        const unsigned cv=result->cv==kConst;
        const auto* fn=d.declarator;
        if(d.specifiers.size!=2+cv||d.specifiers[0].kind!=DeclSpecKind::Keyword||
           d.specifiers[0].keyword!=TokenKind::KW_CONSTEXPR||d.specifiers[1+cv].kind!=DeclSpecKind::Name||
           !expected_param_name(d.specifiers[1+cv].name,p[1]->name)||
           !cast_reference_declarator(fn,ref,false,true)||!expected_param_name(fn->name,f->name))return false;
        const auto& suffix=fn->suffixes[0];
        if(suffix.kind!=DeclaratorSuffixKind::Function||suffix.qualifiers.size!=1||
           suffix.qualifiers[0].kind!=FunctionQualifierKind::Noexcept||suffix.qualifiers[0].has_operand||
           suffix.qualifiers[0].noexcept_operand||!f->parameters||f->parameters!=suffix.parameters||
           f->parameters->ellipsis||f->parameters->has_defaults||f->parameters->parameters.size!=1)return false;
        const auto* a=f->parameters->parameters[0];
        if(!a||a->specifiers.size!=1+cv||a->specifiers[cv].kind!=DeclSpecKind::Name||a->default_argument||
           a->explicit_object||!cast_reference_declarator(a->declarator,ref,false,false))return false;
        if(cv&&(a->specifiers[0].kind!=DeclSpecKind::Keyword||a->specifiers[0].keyword!=TokenKind::KW_CONST||
                d.specifiers[1].kind!=DeclSpecKind::Keyword||d.specifiers[1].keyword!=TokenKind::KW_CONST))return false;
        const auto* id=a->declarator->name->last().identifier;
        const auto* b=f->scope->bindings;
        if(!exchange_parameter(f->scope,b,id,arg)||b->next||!b->dependent||f->scope->directives||
           graph_.names.find(f->template_parameters,id))return false;
        const auto* form=ClassOf(arg->element);
        const auto* c=form&&form->templ?form->templ->pattern:nullptr;
        const auto it=extent_readers_.find(c);
        const auto* n=a->specifiers[cv].name;
        if(!c||it==extent_readers_.end()||(!cv&&!it->second.writable)||c->owner!=f->owner||
           !n||n->global||n->dependent_qualifier||n->typename_keyword||n->components.size!=1||
           !sequence_id(n->last(),c,2)||!invoke_tag(c,f->owner,n->last())||
           !record_form_identity(c,form,false)||!same_type(arg->element->unqualified,form->type)||
           !element_lookup(f->template_parameters,f->owner,c->name,n->location,f->definition_ordinal))return false;
        const auto& args=n->last().arguments;
        if(!selector_written_type_arg(args[0],p[1]->name)||!sequence_value(args[1],p[2]->name)||
           !same_type(form->templ->arguments[0],p[1]->type)||!value_parameter_identity(form->templ->arguments[1],p[2])||
           !same_type(it->second.width,p[0]->value_type)||!same_type(it->second.width,p[2]->value_type))return false;
        const ExtentAccess access{c,bool(cv),move};
        if(!extent_access_body(d,f,h,access,id))return false;
        if(!extent_use(form,n->last().location))return false;
        ++out_.lookup_identity_checks;
        return extent_accesses_.emplace(f,access).second;
    }
