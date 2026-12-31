// SPDX-License-Identifier: Apache-2.0
// Both templates are unselected. Match the allocation prototype and
// range arithmetic only. This is not a witness for a service call.
    bool vec_helper(const FunctionEntity* f) const {
        return f&&vec_.limit&&(f==vec_.limit||f==vec_.allocation);
    }
    bool vec_demand(const Entity* e) const {
        if(!vec_.limit||!e||e->kind!=EntityKind::Function)return false;
        const auto* f=static_cast<const FunctionEntity*>(e);
        return vec_helper(f)||vec_helper(f->primary)||vec_helper(PatternOf(f));
    }
    bool vec_allocation_declaration(const FunctionEntity* f,const Name* n) {
        if(!n||!element_namespace(f->scope,n,cursors_.api,1,1,f->definition_ordinal)||!invoke_component(n->last(),0))
            return false;
        const auto* id=n->last().identifier;
        const auto* api=graph_.names.find(cursors_.api,id);
        const auto* set=api?api->functions:nullptr;
        const auto* b=set?set->binding:nullptr;
        const auto* entry=graph_.names.find(graph_.global,id);
        const auto* original=entry?entry->functions:nullptr;
        const auto* target=b?function(b):nullptr;
        if(!target||set->next||!b->introduced_by_using||b->hidden||b->invisible||b->declared_in!=cursors_.api||
           !b->ordinal||b->ordinal>f->definition_ordinal||!original||original->next||
           function(original->binding)!=target||target->owner!=graph_.global||!target->c_linkage||
           target->member||target->templated||target->internal_linkage||target->is_constexpr||target->is_consteval||
           target->defined||target->body||target->deleted||target->default_arguments||target->unavailable||
           target->instantiated||target->primary||!target->nothrow||!explicit_abi_supported(target)||
           graph_.symbol_attributes(target)||graph_.asm_label(target)||!checked_type(target->type)||
           target->type->kind!=TypeKind::Function||target->type->variadic||target->type->param_count!=1||
           !target->type->params||!same_type(target->type->params[0],vec_.limit->type->element))return false;
        const auto* ret=alloc_pointee(target->type->element);
        return ret&&IsVoid(ret);
    }
    bool vec_maximum(const FunctionEntity* f,const Expr* value,const Identifier* p) {
        using K=TokenKind;
        const auto* divide=iterator_binary(value,K::OP_DIV);
        const auto* minus=divide?iterator_binary(bare(divide->left),K::OP_MINUS):nullptr;
        if(!minus||!minus->left||minus->left->kind!=ExprKind::Cast||!iterator_literal(minus->right,"64")||
           !alloc_extent(divide->right,p)||!units_.policy||!wide_unsigned(f->type->element)||f->type->element->cv)return false;
        const auto& cast=static_cast<const CastExpr&>(*minus->left);
        return cast.cast==K::KW_STATIC_CAST&&cast.type&&cast.type->specifiers.size==1&&
            selector_empty_declarator(cast.type->declarator)&&
            unit_size_name(cast.type->specifiers[0],f->scope,f->type->element)&&
            iterator_literal(cast.operand,"9223372036854775807L");
    }
    bool vec_allocation(const FunctionEntity* f,const Stmt* guard,const Expr* value,const Identifier* p) {
        using K=TokenKind;
        const auto* count=f->scope->bindings;
        const auto* ret=alloc_pointee(f->type->element);
        if(!count||!count->name||!same_type(count->type,vec_.limit->type->element)||!ret||
           ret->kind!=TypeKind::Fundamental||ret->fundamental!=FundamentalType::UnsignedChar)return false;
        const auto* test=inert_branch(guard);
        const auto* either=test?iterator_binary(test->condition.expression,K::OP_LOR):nullptr;
        const auto* compare=either?iterator_binary(either->right,K::OP_GT):nullptr;
        const auto* upper=compare?alloc_call(compare->right,0):nullptr;
        const auto* name=upper?expected_id(upper->callee):nullptr;
        if(!name||guard->selection_init||!slot_nullptr(inert_return(test->then_branch))||
           !opt_id(slot_unary(either->left,K::OP_LNOT),count->name)||!opt_id(compare->left,count->name)||
           name->global||name->typename_keyword||name->components.size!=1||!invoke_component(name->last(),1)||
           name->last().identifier!=vec_.limit->name||!selector_written_type_arg(name->last().arguments[0],p)||
           !element_lookup(f->scope,f->owner,name->last().identifier,name->location,f->definition_ordinal)||
           !value||value->kind!=ExprKind::Cast)return false;
        const auto& cast=static_cast<const CastExpr&>(*value);
        if(cast.cast!=K::KW_STATIC_CAST||!cast.type||cast.type->specifiers.size!=2||
           !cursor_keyword(cast.type->specifiers[0],K::KW_UNSIGNED)||!cursor_keyword(cast.type->specifiers[1],K::KW_CHAR)||
           !cast_reference_declarator(cast.type->declarator,K::OP_STAR,true,false))return false;
        const auto* call=alloc_call(cast.operand,1);
        const auto* width=call?iterator_binary(call->arguments[0],K::OP_STAR):nullptr;
        if(!width||!opt_id(width->left,count->name)||!alloc_extent(width->right,p))return false;
        return vec_allocation_declaration(f,expected_id(call->callee));
    }
    bool vec_functions(const TemplateDecl& t) {
        if(!t.declaration||t.declaration->kind!=DeclKind::Function||vec_.allocation)return false;
        const bool limit=!vec_.limit;
        const auto* f=alloc_function(&t,vec_.detail,1,limit?0:1,limit,true);
        if(!f||!cursor_idle(f)||f->is_operator||!f->definition_ordinal||!isolated_at(f->owner,f->definition_ordinal))return false;
        const auto* entry=graph_.names.find(f->owner,f->name);
        if(!entry||!entry->functions||entry->functions->next)return false;
        const auto& items=f->body->body->items;
        if(items.size!=(limit?2u:3u))return false;
        const auto* p=HeadOf(f)->parameters[0];
        const auto* id=expected_id(alloc_condition(slot_declaration(items[0])));
        if(!id||id->global||id->typename_keyword||id->components.size!=2||
           !invoke_component(id->last(),0)||id->last().identifier!=vec_.member||!invoke_component(id->components[0],1)||
           !invoke_tag(vec_.classes[VP::Supported],vec_.detail,id->components[0])||
           !element_lookup(f->scope,vec_.detail,id->components[0].identifier,id->location,f->definition_ordinal)||
           !selector_written_type_arg(id->components[0].arguments[0],p->name))return false;
        if(limit) {
            if(!vec_maximum(f,inert_return(items[1]),p->name))return false;
            vec_.calls.push_back(VP::Use{vec_.classes[VP::Supported],id->components[0].location,1});
            vec_.limit=f;
        }else {
            if(!vec_allocation(f,items[1],inert_return(items[2]),p->name))return false;
            vec_.allocation=f;
        }
        ++out_.lookup_identity_checks;
        return true;
    }
