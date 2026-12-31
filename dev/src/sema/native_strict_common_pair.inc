// SPDX-License-Identifier: Apache-2.0
// A closed two-type selection: both operands are tested by the checked
// integral predicate on their actual decays. The conditional is unevaluated.
// Neither construction nor arithmetic is authorized for concrete operands.
    struct PairSelector {
        const ClassEntity* predicate;
        const ClassEntity* partial=nullptr;
        bool used=false;
    };
    std::unordered_map<const ClassEntity*,PairSelector> common_selectors_;
    std::unordered_map<const ClassEntity*,bool> common_heads_;
    bool audit_pair_patterns() {
        for(const auto& [cls,done]:common_heads_) {
            const auto loc=cls->templ->definition->location;
            if(!step(loc))return false;
            if(!done) {
                unknown(loc,"missing checked two-type partial specialization");return false;
            }
        }
        for(const auto& [cls,selector]:common_selectors_) {
            const auto loc=cls->templ->definition->location;
            if(!step(loc))return false;
            if(!selector.partial||!selector.used) {
                unknown(loc,"unmatched integral pair selector");return false;
            }
        }
        return true;
    }
    bool pair_condition(const BinaryExpr* both,const ClassEntity* cls,const Scope* owner,
                        const ClassEntity*& pred,const Type* const* actual) {
        if(!both||!owner||owner->kind!=ScopeKind::Namespace||cls->scope->directives||
           !isolated_at(cls->owner,cls->templ->definition_ordinal))return false;
        const auto* f=cls->templ;
        for(uint32_t i=0;i<2;++i) {
            const auto* p=f->head->parameters[i];
            const auto* n=expected_id(i?both->right:both->left);
            if(!n||n->global||n->typename_keyword||n->components.size!=2)return false;
            const auto& first=n->components[0];const auto& last=n->last();
            if(first.kind!=NameComponentKind::Identifier||first.template_keyword||!first.has_arguments||
               first.arguments.size!=1||last.kind!=NameComponentKind::Identifier||last.template_keyword||last.has_arguments||
               graph_.names.find(f->definition_parameters,first.identifier)||graph_.names.find(cls->scope,first.identifier)||
               (owner!=cls->owner&&graph_.names.find(cls->owner,first.identifier)))return false;
            const auto* entry=graph_.names.find(owner,first.identifier);
            const auto* tag=entry?entry->tag:nullptr;
            const auto* current=tag&&IsClassTemplate(tag)&&tag->entity&&tag->entity->kind==EntityKind::Class?
                static_cast<const ClassEntity*>(tag->entity):nullptr;
            const auto it=inert_shape_predicates_.find(current);
            if(it==inert_shape_predicates_.end()||current->owner!=owner||!tag->ordinal||
               tag->ordinal>f->definition_ordinal||tag->declared_in!=owner||tag->introduced_by_using||
               current->name!=first.identifier||last.identifier!=trivial_copy_value_member(it->second)||
               (pred&&pred!=current))return false;
            const auto* e=current->templ->definition->bases[0].name->last().arguments[0].expression;
            if(!e||e->kind!=ExprKind::BuiltinTrait||static_cast<const BuiltinTraitExpr*>(e)->trait!=GnuTrait::IsIntegral)return false;
            pred=current;
            const auto& arg=first.arguments[0];
            if(actual?!shape_ref_argument(arg,actual[i],p,GnuTrait::Decay,false):
                       !selector_written_type_arg(arg,p->name))return false;
            const auto* type=actual?actual[i]:p->type;
            const auto* selected=analyzer_.existing_unary_class_specialization(pred,type);
            if(!selected||!selected->templ||selected->templ->pattern!=pred||!selected->templ->dependent||
               selected->templ->argument_count!=1||!selected->templ->arguments||
               !same_type(selected->templ->arguments[0],type))return false;
            shape_delegates_.insert(selected);
        }
        return true;
    }
    bool common_assertion(const TemplateDecl& t,const ClassEntity* cls,const Expr* condition) {
        const auto* f=cls->templ;const auto* h=f->head;const auto* scope=f->definition_parameters;
        if(h->count==1) {
            const auto* eq=expected_binary(condition,TokenKind::OP_EQ);
            if(h->trailing_pack||!shape_named_pack(t,h,scope,0)||!eq||!eq->left||eq->left->kind!=ExprKind::SizeofPack||
               static_cast<const SizeofPackExpr*>(eq->left)->pack!=h->parameters[0]->name||
               !expected_literal(eq->right,"2")||!common_heads_.emplace(cls,false).second)return false;
        }else {
            const auto* both=expected_binary(condition,TokenKind::OP_LAND);
            const ClassEntity* pred=nullptr;
            if(h->count!=3||h->trailing_pack!=3||!integral_guard_head(t,h,scope,cls->owner)||
               !selector_bool_head(t.parameters->parameters[2],h->parameters[2],scope,true,2)||
               !pair_condition(both,cls,cls->owner->parent,pred,nullptr)||
               !common_selectors_.emplace(cls,PairSelector{pred}).second)return false;
        }
        return true;
    }
    static bool empty_value_expression(const Expr* e,const Identifier* id) {
        const auto* x=e&&e->kind==ExprKind::FunctionalCast?static_cast<const FunctionalCastExpr*>(e):nullptr;
        return x&&!x->compound_type&&!x->compound_static&&!x->compound_static_copy&&!x->compound_storage&&
            x->type.size==1&&x->type[0].kind==DeclSpecKind::Name&&expected_param_name(x->type[0].name,id)&&
            x->arguments.empty()&&!x->aggregate&&x->braced&&x->braced->elements.empty()&&
            !x->braced->designators&&!x->braced->has_c_designators;
    }
    bool common_result(const ClassEntity* cls,const AliasDecl& alias) {
        const auto* f=cls->templ;const auto* h=f->head;
        auto it=common_selectors_.find(f->pattern);
        if(it==common_selectors_.end()||it->second.partial||f->argument_count!=3||!f->arguments||
           alias.attributes||!iterator_alias_binding(cls,alias.declared,alias.name)||!alias.type||
           alias.type->specifiers.size!=1||alias.type->specifiers[0].kind!=DeclSpecKind::Decltype||
           !selector_empty_declarator(alias.type->declarator))return false;
        const auto& args=f->definition->name->last().arguments;
        if(args.size!=3||args[2].pack||args[2].type||!expected_true(args[2].expression))return false;
        const auto* v=f->arguments[2];
        if(!v||v->kind!=TypeKind::Value||v->entity||v->bound!=1||!checked_type(v)||
           !same_type(v->element,f->pattern->templ->head->parameters[2]->value_type))return false;
        const auto* e=alias.type->specifiers[0].operand;
        if(!e||e->kind!=ExprKind::Conditional)return false;
        const auto& op=static_cast<const ConditionalExpr&>(*e);
        if(!op.condition||op.condition->kind!=ExprKind::KeywordLiteral||
           static_cast<const KeywordLiteralExpr*>(op.condition)->keyword!=TokenKind::KW_FALSE)return false;
        for(uint32_t i=0;i<2;++i)
            if(!selector_written_type_arg(args[i],h->parameters[i]->name)||
               !same_type(f->arguments[i],h->parameters[i]->type)||
               !empty_value_expression(i?op.else_expr:op.then_expr,h->parameters[i]->name))return false;
        const auto* type=alias.declared->type;
        if(!type||type->kind!=TypeKind::TemplateParameter||type->cv||!type->entity||
           type->entity->kind!=EntityKind::TemplateParameter)return false;
        const auto* m=static_cast<const TemplateParameterEntity*>(type->entity);
        if(m->canonical!=m||m->pending||m->non_type||m->pack||m->template_template||m->qualifier||
           m->expression!=e||m->expression_scope!=cls->scope||!same_type(type,m->type))return false;
        it->second.partial=cls;
        return true;
    }
    bool common_composition(const ClassEntity* cls,const BaseSpecifier& wb) {
        const auto* f=cls->templ;const auto* h=f->head;
        auto it=common_heads_.find(f->pattern);
        if(it==common_heads_.end()||it->second||f->argument_count!=1||!f->arguments||!f->arguments[0]||
           f->definition->name->last().arguments.size!=2||wb.is_virtual||wb.virtual_first||wb.pack||!wb.dependent||
           (wb.has_access&&wb.access!=TokenKind::KW_PUBLIC))return false;
        const auto* pack=f->arguments[0];
        if(pack->kind!=TypeKind::Pack||pack->param_count!=2||!pack->params||!checked_type(pack))return false;
        const auto* n=wb.name;
        if(!n||n->global||n->typename_keyword||n->dependent_qualifier||n->components.size!=2)return false;
        const auto& first=n->components[0];const auto& last=n->last();
        if(first.kind!=NameComponentKind::Identifier||first.has_arguments||first.template_keyword||
           last.kind!=NameComponentKind::Identifier||last.template_keyword||!last.has_arguments||
           last.arguments.size!=3||last.arguments[2].type||last.arguments[2].pack||
           graph_.names.find(f->definition_parameters,first.identifier))return false;
        const auto* target=graph_.logical_or_bases.find(&wb);
        const auto* base=target&&!target->cv?ClassOf(target):nullptr;
        const auto* bf=base?base->templ:nullptr;
        const auto selected=common_selectors_.find(bf?bf->pattern:nullptr);
        if(selected==common_selectors_.end()||!selected->second.partial||bf->argument_count!=3||
           !bf->arguments||!bf->dependent||bf->role!=TemplateRole::Specialization||!same_type(base->type,target))return false;
        const auto* selector=bf->pattern;
        const auto* ns=graph_.names.find(cls->owner,first.identifier);
        const auto* b=ns?ns->type:nullptr;
        const auto* scope=selector->owner;
        if(!b||b->kind!=BindingKind::Namespace||b->introduced_by_using||!scope->entity||
           b->entity!=scope->entity||b->declared_in!=cls->owner||scope->parent!=cls->owner||
           selector->name!=last.identifier)return false;
        const auto* tag=graph_.names.find(scope,last.identifier);
        if(!tag||!tag->tag||tag->tag->entity!=selector||tag->tag->introduced_by_using)return false;
        for(uint32_t i=0;i<2;++i) {
            const auto* p=h->parameters[i];
            if(!selector_written_type_arg(f->definition->name->last().arguments[i],p->name)||
               !same_type(pack->params[i],p->type)||
               !shape_ref_argument(last.arguments[i],bf->arguments[i],p,GnuTrait::Decay,false))return false;
        }
        const auto* v=bf->arguments[2];
        const auto* condition=last.arguments[2].expression;
        if(!v||v->kind!=TypeKind::TemplateParameter||!v->entity||v->entity->kind!=EntityKind::TemplateParameter)return false;
        const auto* arg=static_cast<const TemplateParameterEntity*>(v->entity);
        const auto* predicate=selected->second.predicate;
        if(!arg->non_type||arg->canonical!=arg||arg->pending||arg->qualifier||arg->pack||arg->template_template||
           arg->expression!=condition||arg->expression_scope!=f->definition_parameters||!same_type(v,arg->type)||
           !pair_condition(expected_binary(condition,TokenKind::OP_LAND),cls,cls->owner,predicate,bf->arguments))return false;
        shape_delegates_.insert(base);
        selected->second.used=true;
        it->second=true;
        return true;
    }
    bool common_pair_declaration(const TemplateDecl& t,const Scope* owner) {
        const auto& d=static_cast<const ClassDecl&>(*t.declaration);
        const auto* w=d.specifier.kind==DeclSpecKind::Class?d.specifier.class_specifier:nullptr;
        if(!w||!w->name||w->name->components.size!=1||w->members.size>1||w->bases.size>1)return false;
        const bool partial=w->name->last().has_arguments;
        const auto* member=w->members.size?w->members[0]:nullptr;
        const auto* cond=shape_assertion(member);
        if(!partial?(!cond||w->has_base_clause||!w->bases.empty()):
           (common_heads_.empty()&&common_selectors_.empty()))return false;
        const auto* cls=shape_skeleton(t,owner,w);
        if(!cls)return false;
        const auto* f=cls->templ;
        if(!partial) {
            if(!common_assertion(t,cls,cond))return false;
        }else {
            if(f->head->count!=2||f->head->trailing_pack!=2||
               !integral_guard_head(t,f->head,f->definition_parameters,owner))return false;
            if(w->has_base_clause) {
                if(!w->members.empty()||w->bases.size!=1||!common_composition(cls,w->bases[0]))return false;
            }else if(!w->bases.empty()||!member||member->kind!=DeclKind::Alias||
                     !common_result(cls,static_cast<const AliasDecl&>(*member)))return false;
        }
        if(!type_only_patterns_.insert(cls).second)return false;
        ++out_.lookup_identity_checks;
        return true;
    }
