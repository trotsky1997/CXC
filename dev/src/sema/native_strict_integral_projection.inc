// SPDX-License-Identifier: Apache-2.0
// Dependent enum conversions and shifts. These expressions have no typed
// evaluation yet. In particular this is not a proof of the shift amount.
// The specialization cache, explicit and runtime demand audits stay closed.
    bool integral_enum_parameter(const Type* type,const Scope* owner) {
        if(!type||type->kind!=TypeKind::Enum||type->cv||!type->entity||type->entity->kind!=EntityKind::Enum||
           !same_type(type,type->entity->type))return false;
        const auto* en=static_cast<const EnumEntity*>(type->entity);
        if(!en->defined||!en->fixed||!en->scoped||en->negative||en->templ||en->definition_active||
           !en->name||en->owner!=owner||!en->scope||en->scope->parent!=owner||!en->definition||
           !byte_type(en->underlying)||en->underlying->cv||!checked_type(en->underlying))return false;
        const auto* entry=graph_.names.find(owner,en->name);
        const auto* b=entry?entry->tag:nullptr;
        return b&&b->kind==BindingKind::Type&&b->entity==en&&b->declared_in==owner&&b->scoped&&
            !b->introduced_by_using&&!b->hidden&&!b->invisible&&binding_identity(b);
    }
    const ClassEntity* integral_result(const Name* n,const FunctionEntity* f,const TemplateParameterEntity* p,
                                       const Type* enumeration,bool compound) {
        if(!n||n->global||n->typename_keyword||n->dependent_qualifier||n->components.size!=2)return nullptr;
        const auto& first=n->components[0];const auto& second=n->last();
        if(first.kind!=NameComponentKind::Identifier||first.template_keyword||first.has_arguments||
           second.kind!=NameComponentKind::Identifier||second.template_keyword||!second.has_arguments||
           second.arguments.size!=2||!selector_written_type_arg(second.arguments[0],p->name)||
           graph_.names.find(f->template_parameters,first.identifier))return nullptr;
        const auto* entry=graph_.names.find(f->owner,first.identifier);
        const auto* ns=entry?entry->type:nullptr;
        if(!ns||ns->kind!=BindingKind::Namespace||!ns->entity||ns->entity->kind!=EntityKind::Namespace||
           ns->entity->name!=first.identifier||ns->declared_in!=f->owner||ns->introduced_by_using)return nullptr;
        const auto* scope=static_cast<const NamespaceEntity*>(ns->entity)->scope;
        if(!scope||scope->parent!=f->owner||scope->entity!=ns->entity)return nullptr;
        const auto* alias=graph_.names.find(scope,second.identifier);
        const auto it=integral_aliases_.find(alias?alias->type:nullptr);
        if(it==integral_aliases_.end()||it->second->owner!=scope)return nullptr;
        const auto& arg=second.arguments[1];
        const auto* result=f->is_operator?f->type->params[0]:p->type;
        if(compound) {
            if(arg.pack||arg.expression||!arg.type||arg.type->specifiers.size!=1||
               arg.type->specifiers[0].kind!=DeclSpecKind::Name||
               !expected_param_name(arg.type->specifiers[0].name,enumeration->entity->name)||
               !cast_reference_declarator(arg.type->declarator,TokenKind::OP_AMP,true,false))return nullptr;
        }else if(!selector_written_type_arg(arg,f->is_operator?enumeration->entity->name:p->name))return nullptr;
        return integral_member(f->type->element,it->second,p->type,result)?it->second:nullptr;
    }
    static const CastExpr* integral_cast(const Expr* e) {
        if(!e||e->facts||e->kind!=ExprKind::Cast)return nullptr;
        const auto* cast=static_cast<const CastExpr*>(e);
        return cast->cast==TokenKind::KW_STATIC_CAST&&cast->operand&&cast->type&&
            selector_empty_declarator(cast->type->declarator)?cast:nullptr;
    }
    static bool integral_id(const Expr* e,const Identifier* name) {
        return e&&e->kind==ExprKind::Id&&!e->facts&&unqualified_id(e,name);
    }
    bool integral_body(const FunctionDecl& d,const FunctionEntity* f,const Identifier* param,
                       const Identifier* enumeration,const Identifier* value,const Identifier* distance,bool compound) {
        const auto& body=d.body;
        const auto* block=f->scope->children;
        if(!block||block->kind!=ScopeKind::Block||block->parent!=f->scope||block->next_sibling||
           block->bindings||block->children||f->body!=&body||body.try_block||body.ctor_initializer||
           body.reserved_call||!body.body||body.body->items.size!=1)return false;
        const auto* s=body.body->items[0];
        if(!s||s->kind!=StmtKind::Return||!step(s->location))return false;
        const auto* e=static_cast<const ValueStmt*>(s)->value;
        if(compound) {
            const auto* assign=expected_binary(e,TokenKind::OP_ASS,ExprKind::Assign);
            if(!assign||assign->facts||!integral_id(assign->left,value))return false;
            e=assign->right;
        }else {
            const auto* cast=integral_cast(e);
            if(!cast||!expected_param_name(transform_name(cast->type),distance?enumeration:param))return false;
            e=cast->operand;
            if(!distance)return integral_id(e,value);
        }
        const bool left=f->operator_token==TokenKind::OP_LSHIFT||f->operator_token==TokenKind::OP_LSHIFTASS;
        const auto* shift=expected_binary(e,left?TokenKind::OP_LSHIFT:TokenKind::OP_RSHIFT);
        if(!shift||shift->facts||!integral_id(shift->right,distance))return false;
        if(compound)return integral_id(shift->left,value);
        const auto* cast=integral_cast(shift->left);
        if(!cast||!integral_id(cast->operand,value))return false;
        const auto& specs=cast->type->specifiers;
        return specs.size==2&&specs[0].kind==DeclSpecKind::Keyword&&specs[0].keyword==TokenKind::KW_UNSIGNED&&
            specs[1].kind==DeclSpecKind::Keyword&&specs[1].keyword==TokenKind::KW_INT;
    }
    bool integral_signature(const FunctionDecl& d,const FunctionEntity* f,const TemplateParameterEntity* p) {
        const auto* t=f->type;
        const auto* fn=d.declarator;
        const unsigned count=f->is_operator?2:1;
        if(!t||t->kind!=TypeKind::Function||t->cv||t->variadic||t->target!=target_model::Target::Linux||
           t->param_count!=count||!t->params||!t->params[0]||!same_type(t,f->signature)||
           d.attributes||d.specifiers.size!=2||d.specifiers[0].kind!=DeclSpecKind::Keyword||
           d.specifiers[0].keyword!=TokenKind::KW_CONSTEXPR||d.specifiers[1].kind!=DeclSpecKind::Name||
           !fn||fn->attributes||fn->abstract||fn->nested||fn->pack!=PackPosition::None||fn->c_prototype_star||
           fn->c_nested_type_attributes||!fn->pointers.empty()||fn->suffixes.size!=1||
           !fn->name||fn->name->global||fn->name->components.size!=1)return false;
        bool compound=false;
        if(f->is_operator) {
            const auto& op=fn->name->last();
            compound=op.op==TokenKind::OP_LSHIFTASS||op.op==TokenKind::OP_RSHIFTASS;
            if(op.kind!=NameComponentKind::Operator||op.array_form||op.alternative||op.has_arguments||
               op.template_keyword||f->operator_array||f->operator_token!=op.op||
               (!compound&&op.op!=TokenKind::OP_LSHIFT&&op.op!=TokenKind::OP_RSHIFT)||
               !same_type(t->params[1],p->type))return false;
        }else if(!expected_param_name(fn->name,f->name))return false;
        const auto* first=t->params[0];
        if(compound&&(first->kind!=TypeKind::LValueReference||first->cv||!checked_type(first)))return false;
        const auto* type=compound?first->element:first;
        if(!integral_enum_parameter(type,f->owner))return false;
        const auto* primary=integral_result(d.specifiers[1].name,f,p,type,compound);
        if(!primary)return false;
        const auto& suffix=fn->suffixes[0];
        const auto* params=suffix.parameters;
        if(suffix.kind!=DeclaratorSuffixKind::Function||suffix.qualifiers.size!=1||
           suffix.qualifiers[0].kind!=FunctionQualifierKind::Noexcept||suffix.qualifiers[0].has_operand||
           suffix.qualifiers[0].noexcept_operand||!params||params!=f->parameters||params->has_defaults||
           params->ellipsis||params->parameters.size!=count)return false;
        const Identifier* names[2]={};
        const auto* actual=f->scope->bindings;
        for(unsigned i=0;i<count;++i) {
            const auto* x=params->parameters[i];
            if(!x||x->default_argument||x->explicit_object||x->specifiers.size!=1||
               x->specifiers[0].kind!=DeclSpecKind::Name||
               !expected_param_name(x->specifiers[0].name,i?p->name:type->entity->name))return false;
            const auto* decl=x->declarator;
            if(compound&&!i) {
                if(!cast_reference_declarator(decl,TokenKind::OP_AMP,false,false))return false;
            }else if(!decl||decl->abstract||decl->nested||decl->attributes||!decl->pointers.empty()||
                     !decl->suffixes.empty()||decl->pack!=PackPosition::None||decl->c_prototype_star||
                     decl->c_nested_type_attributes||!plain_name(decl->name)||decl->name->qualified())return false;
            names[i]=decl->name->last().identifier;
            if(!names[i]||names[i]==type->entity->name||names[i]==p->name||
               !exchange_parameter(f->scope,actual,names[i],t->params[i]))return false;
            actual=actual->next;
        }
        if(actual||!integral_body(d,f,p->name,type->entity->name,names[0],names[1],compound))return false;
        return inert_functions_.emplace(f,InertPattern{InertRole::IntegralProjection,primary}).second;
    }
