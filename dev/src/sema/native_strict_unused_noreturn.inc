// SPDX-License-Identifier: Apache-2.0
// Inside Check. A declaration of an unreferenced termination hook adds
// no CFG exit. Calls and definitions still require explicit ABI support.
    std::unordered_set<const FunctionEntity*> unused_terminators_;
    bool unused_terminator(const SimpleDecl& s,const InitDeclarator& i,const Scope* owner) {
        const auto* a=s.attributes;
        const auto* b=i.declared;
        const auto* f=function(b);
        const auto* d=i.declarator;
        if(!f||!f->noreturn||!tag_mode(owner)||!a||a->kind!=AttributeKind::NoReturn||
           !a->standard||a->gnu||a->on_type||a->on_class||a->next||a->pack||a->expression||
           s.decomposition||s.declarators.size!=1||i.initializer||s.specifiers.size!=1||
           !search_word(s.specifiers[0],TokenKind::KW_VOID))return false;
        if(!d||d->abstract||d->attributes||d->nested||d->pack!=PackPosition::None||
           d->c_prototype_star||d->c_nested_type_attributes||!d->pointers.empty()||
           !plain_name(d->name)||d->name->qualified()||d->name->typename_keyword||
           d->name->last().identifier!=f->name||d->suffixes.size!=1)return false;
        if(!b||b->kind!=BindingKind::Function||b->entity!=f||b->name!=f->name||
           b->declared_in!=owner||b->hidden||b->invisible||b->introduced_by_using||
           !binding_identity(b)||f->owner!=owner||f->internal_linkage||f->is_static||
           (f->c_linkage&&owner!=graph_.global)||f->is_inline||f->templated||f->member||
           f->is_operator||f->is_consteval||f->is_constexpr||f->implicit||f->explicit_object||
           f->instantiated||f->primary||f->explicit_specialization||f->explicit_instantiation||
           f->extern_instantiation||f->used||f->naked||f->always_inline||f->gnu_inline||
           f->unavailable||f->overloadable||f->builtin!=BuiltinFunction::None||
           f->allocation!=AllocationRole::None||graph_.asm_label(f)||graph_.symbol_attributes(f)||
           graph_.object_alias_index.find(f)!=PointerMap::kMissing)return false;
        if(f->body||f->defined||f->defaulted||f->deleted||f->definition_demanded||
           f->odr_use_observations||f->last_demand||f->demands||f->contracts||f->default_arguments||
           f->constraint_predicate||f->noexcept_pending||!f->type||!checked_type(f->type))return false;
        const auto* t=f->type->canonical;
        const auto& suffix=d->suffixes[0];
        if(!t||t->kind!=TypeKind::Function||t->cv||t->function_cv||t->param_count||t->variadic||
           t->dependence==2||t->target!=target_model::Target::Linux||!checked_type(t->element)||
           !IsVoid(t->element)||t->element->cv||suffix.kind!=DeclaratorSuffixKind::Function||
           !f->parameters||f->parameters!=suffix.parameters||f->parameters->ellipsis||
           !f->parameters->parameters.empty()||f->parameters->has_defaults||
           suffix.qualifiers.size!=(f->nothrow?1u:0u))return false;
        if(f->nothrow&&(suffix.qualifiers[0].kind!=FunctionQualifierKind::Noexcept||
           suffix.qualifiers[0].has_operand||suffix.qualifiers[0].noexcept_operand))return false;
        const auto* entry=graph_.names.find(owner,b->name);
        if(!entry||!entry->functions||entry->functions->next||entry->functions->binding!=b||
           !unused_terminators_.insert(f).second)return false;
        ++out_.lookup_identity_checks;
        out_.unused_terminators.push_back(f);
        return true;
    }
