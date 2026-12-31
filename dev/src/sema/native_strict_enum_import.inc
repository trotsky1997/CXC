// SPDX-License-Identifier: Apache-2.0
// One direct namespace nomination, consumed by a sibling's sole function
// prototype. A private sibling may only appear with a proved counted
// parser. Prove the written enum parameter names the earlier definition.
// The declaration still goes through the ABI check. This supplies neither
// a summary nor permission to execute a definition.
    const FunctionEntity *parser_helper_=nullptr,*parser_entry_=nullptr;
    const FunctionDecl *parser_helper_decl_=nullptr,*parser_entry_decl_=nullptr;
    bool enum_import(const UsingDecl& d,const Scope* owner,const Decl* next) {
        const auto* n=d.target;
        if(summaries_||analyzer_.c_source()||!owner||owner==graph_.global||
           owner->kind!=ScopeKind::Namespace||owner->parent!=graph_.global||
           !owner->entity||owner->entity->kind!=EntityKind::Namespace||!owner->entity->name||
           !plain_name(n)||n->components.size!=1||n->typename_keyword||d.typename_keyword||d.if_exists||
           d.pack||d.expanded_pack||d.using_enum||!d.expanded.empty()||d.following||
           !next||next->kind!=DeclKind::Simple||!step(next->location))return false;
        const auto* ns=static_cast<const NamespaceEntity*>(owner->entity);
        const auto* link=owner->directives;
        if(ns->internal||ns->is_inline||ns->scope!=owner||ns->inline_members||!link||link->next||
           !link->ordinal||link->ordinal>graph_.bindings)return false;
        const auto* source=invoke_namespace(graph_.global,n->last(),link->ordinal);
        if(!source||source==owner||source!=link->scope||source->directives||
           source->entity->name!=n->last().identifier||
           static_cast<const NamespaceEntity*>(source->entity)->internal||
           (!n->global&&graph_.names.find(owner,n->last().identifier)))return false;
        const auto& proto=static_cast<const SimpleDecl&>(*next);
        if(proto.attributes||proto.decomposition||proto.declarators.size!=1||
           proto.specifiers.size!=1||!search_word(proto.specifiers[0],TokenKind::KW_BOOL))return false;
        const auto& x=proto.declarators[0];
        const auto* b=x.declared;
        const auto* f=function(b);
        const auto* w=x.declarator;
        if(!f||b!=owner->bindings||b->ordinal<=link->ordinal||f->owner!=owner||f->member||f->templated||
           f->is_static||f->c_linkage||f->default_arguments||!explicit_abi_supported(f)||
           !query_lookup(owner,f,false)||!w||x.initializer||w->attributes||w->nested||
           !expected_param_name(w->name,f->name)||!w->pointers.empty()||w->suffixes.size!=1||
           w->suffixes[0].kind!=DeclaratorSuffixKind::Function)return false;
        const FunctionEntity* helper=nullptr;
        for(auto* line=b->next;line;line=line->next) {
            if(!step(next->location)||line->introduced_by_using)return false;
            if(line->entity==f)continue;
            const auto* g=function(line);
            if(!g||helper||parser_entry_||!f->defined||g->member||g->owner!=owner||
               !g->internal_linkage||!g->defined||!g->nothrow||!g->type||g->type->param_count!=5||
               !query_lookup(owner,g,false))return false;
            helper=g;
        }
        const auto* params=w->suffixes[0].parameters;
        const auto* t=f->type?f->type->canonical:nullptr;
        if(!t||t->kind!=TypeKind::Function||!pair_bool(t->element)||!params||params->ellipsis||
           params->has_defaults||!t->param_count||t->param_count>2||!t->params||
           params->parameters.size!=t->param_count)return false;
        const unsigned i=t->param_count-1;
        const auto* p=params->parameters[i];
        const auto* arg=t->params[i];
        if(!p||p->explicit_object||p->default_argument||p->specifiers.size!=1||
           p->specifiers[0].kind!=DeclSpecKind::Name||!p->declarator||
           !cast_reference_declarator(p->declarator,TokenKind::OP_AMP,false,false)||
           !arg||arg->kind!=TypeKind::LValueReference||arg->cv||!enum_type(arg->element))return false;
        const auto* e=arg->element->entity;
        if(e->owner!=source||!e->name||!expected_param_name(p->specifiers[0].name,e->name)||
           graph_.names.find(owner,e->name)||graph_.names.find(graph_.global,e->name))return false;
        const auto* entry=graph_.names.find(source,e->name);
        const auto* tag=entry?entry->tag:nullptr;
        if(!tag||tag!=entry->type||entry->value||entry->functions||tag->entity!=e||
           tag->introduced_by_using||!binding_identity(tag)||tag->declared_in!=source||
           !tag->ordinal||tag->ordinal>=link->ordinal)return false;
        if(helper) {
            if(t->param_count!=2||!string_const_ref(t->params[0]))return false;
            parser_entry_=f;parser_helper_=helper;
        }
        ++out_.lookup_identity_checks;
        return true;
    }
