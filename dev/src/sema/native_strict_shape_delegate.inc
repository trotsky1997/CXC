// SPDX-License-Identifier: Apache-2.0
// Dependent direct bases of the form P<T>, P<T, ref<T>>, or P<ref<T>,
// ref<T>>. Use the type sema actually selected at the written base site.
    std::unordered_set<const ClassEntity*> shape_delegates_;
    static const Identifier* shape_ref_input(const Expr* expr,GnuTrait kind,bool is_const) {
        const auto* x=expr&&expr->kind==ExprKind::BuiltinTrait?static_cast<const BuiltinTraitExpr*>(expr):nullptr;
        if(!x||x->trait!=kind||x->operand||x->types.size!=1||!x->types[0])return nullptr;
        const auto* id=x->types[0];
        if(!selector_empty_declarator(id->declarator)||id->specifiers.size!=(is_const?2u:1u)||
           (is_const&&(id->specifiers[0].kind!=DeclSpecKind::Keyword||
                       id->specifiers[0].keyword!=TokenKind::KW_CONST)))return nullptr;
        const auto& part=id->specifiers[is_const?1u:0u];
        const auto* n=part.kind==DeclSpecKind::Name?part.name:nullptr;
        return plain_name(n)&&!n->qualified()?n->last().identifier:nullptr;
    }
    bool shape_ref_argument(const TemplateArgument& arg,const Type* actual,const TemplateParameterEntity* p,
                            GnuTrait kind,bool is_const) {
        return !arg.pack&&!arg.expression&&shape_transform_type(arg.type,actual,p,kind,is_const);
    }
    bool shape_transform_type(const TypeId* x,const Type* actual,const TemplateParameterEntity* p,
                              GnuTrait kind,bool is_const,const Scope* lexical=nullptr) {
        if(!x||x->specifiers.size!=1||x->specifiers[0].kind!=DeclSpecKind::Decltype||
           !selector_empty_declarator(x->declarator)||shape_ref_input(x->specifiers[0].operand,kind,is_const)!=p->name||
           !actual||actual->kind!=TypeKind::TemplateParameter||actual->cv||!checked_type(actual)||
           !actual->entity||actual->entity->kind!=EntityKind::TemplateParameter)return false;
        // Canonical placeholders can be shared by different template heads.
        // Check the stored expression against its own definition's parameter
        // and require the identical positional type, not name equality.
        const auto* m=static_cast<const TemplateParameterEntity*>(actual->entity);
        if(m->non_type||m->template_template||m->pack||m->qualifier||m->pending||m->canonical!=m||
           !m->expression_scope||!same_type(actual,m->type))return false;
        const auto* id=shape_ref_input(m->expression,kind,is_const);
        if(!id)return false;
        const auto* scope=m->expression_scope;
        if(scope->kind==ScopeKind::Class) {
            const auto* original=scope->entity&&scope->entity->kind==EntityKind::Class?
                static_cast<const ClassEntity*>(scope->entity):nullptr;
            if(!original||original->scope!=scope||original->bases||original->dependent_bases||
               (scope!=lexical&&!builtin_transforms_.contains(original))||
               scope->directives||graph_.names.find(scope,id))return false;
            scope=scope->parent;
        }
        if(!scope||scope->kind!=ScopeKind::TemplateParameters)return false;
        const auto* e=graph_.names.find(scope,id);
        const auto* b=e?e->type:nullptr;
        if(!b||!b->entity||b->entity->kind!=EntityKind::TemplateParameter||b->declared_in!=scope||
           b->introduced_by_using||!same_type(b->type,p->type))return false;
        const auto* original=static_cast<const TemplateParameterEntity*>(b->entity);
        return original->canonical==p->canonical&&original->owner==scope&&original->name==id;
    }
    bool shape_delegate(const ClassEntity* cls,const BaseSpecifier& wb,const NameComponent& name) {
        const auto* ty=graph_.logical_or_bases.find(&wb);
        const auto* c=ty&&!ty->cv?ClassOf(ty):nullptr;
        const auto* f=c?c->templ:nullptr;
        const auto* primary=f?f->pattern:nullptr;
        auto it=inert_shape_predicates_.find(primary);
        if(it==inert_shape_predicates_.end()||cls->templ->head->count!=1||primary->owner!=cls->owner||
           primary->name!=name.identifier||primary->templ->head->count!=2||!same_type(ty,c->type)||
           f->argument_count!=2||!f->arguments||!f->dependent||f->role!=TemplateRole::Specialization||
           f->partial||f->alias_stand_in||f->definition||f->explicit_specialization||
           f->explicit_instantiation||f->extern_instantiation)return false;
        const auto* entry=graph_.names.find(cls->owner,name.identifier);
        const auto* tag=entry?entry->tag:nullptr;
        if(!tag||!IsClassTemplate(tag)||tag->entity!=primary||tag->declared_in!=cls->owner||
           tag->introduced_by_using||tag->hidden||tag->invisible)return false;
        const auto* param=cls->templ->head->parameters[0];
        const auto* last=f->arguments[1];
        if(primary->templ->head->trailing_pack==1) {
            if(!selector_written_type_arg(name.arguments[0],param->name)||!same_type(f->arguments[0],param->type)||
               !last||last->kind!=TypeKind::Pack||last->param_count!=name.arguments.size-1||!checked_type(last))return false;
            last=last->param_count&&last->params?last->params[0]:nullptr;
        }else if(name.arguments.size!=2||
                 !shape_ref_argument(name.arguments[0],f->arguments[0],param,GnuTrait::AddLvalueReference,false))return false;
        if(name.arguments.size==2&&
           !shape_ref_argument(name.arguments[1],last,param,GnuTrait::AddLvalueReference,true)&&
           !shape_ref_argument(name.arguments[1],last,param,GnuTrait::AddRvalueReference,false))return false;
        if(!inert_shape_predicates_.emplace(cls,it->second).second||!type_only_patterns_.insert(cls).second)return false;
        shape_delegates_.insert(c);
        ++out_.lookup_identity_checks;
        return true;
    }
