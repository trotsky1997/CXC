// SPDX-License-Identifier: Apache-2.0
// Only the declaration pattern is admitted. Arithmetic on an instantiated
// position would require an independent layout and member-demand proof.
    struct StreamPosition {
        const ClassEntity* primary=nullptr;
        const Binding* alias=nullptr;
        const VariableEntity* offset=nullptr;
        const VariableEntity* state=nullptr;
        std::array<const FunctionEntity*,10> methods{};
    } stream_;
    bool stream_class(const ClassEntity* c) const {
        return stream_.primary&&c&&(c==stream_.primary||c==units_.position||
            (c->templ&&c->templ->pattern==stream_.primary));
    }
    const VariableEntity* stream_field(const ClassEntity* c,const Decl* d,const DataMember* m,unsigned i) {
        const auto* v=m?initialized_private_field(c,d,m):nullptr;
        if(!v||m->ordinal!=i||v->type->cv||v->asm_gpr||graph_.asm_label(v)||graph_.symbol_attributes(v))
            return nullptr;
        const auto& decl=static_cast<const SimpleDecl&>(*d);
        const auto* a=v->member_initializer;
        if(decl.specifiers.size!=1||!a->arguments.empty()||a->array_copy||a->array_element||
           a->parenthesized_aggregate)return nullptr;
        if(i) {
            const auto* p=c->templ->head->parameters[0];
            if(!view_named(decl.specifiers[0],p->name)||!same_type(v->type,p->type)||
               a->kind!=InitializerKind::Braced||a->expression->kind!=ExprKind::BracedInit)return nullptr;
            const auto& list=static_cast<const BracedInitList&>(*a->expression);
            if(!list.elements.empty()||list.has_c_designators||list.designators||!list.c_designators.empty()||
               list.union_member||list.result_source)return nullptr;
        }else if(!wide_signed(v->type)||a->kind!=InitializerKind::Assign||!expected_literal(a->expression,"0"))
            return nullptr;
        return v;
    }
    bool stream_adjust(const Stmt* s,TokenKind op,const Identifier* dst,const Identifier* amount) {
        const auto* e=expected_binary(slot_expression(s),op,ExprKind::Assign);
        return e&&!e->facts&&opt_id(e->left,dst)&&opt_id(e->right,amount);
    }
    bool stream_copy(const CompoundItems& body,TokenKind op,const Identifier* arg) {
        const auto* d=slot_declaration(body[0]);
        if(!d||d->kind!=DeclKind::Simple)return false;
        const auto& decl=static_cast<const SimpleDecl&>(*d);
        if(decl.attributes||decl.decomposition||decl.specifiers.size!=1||decl.declarators.size!=1||
           !search_word(decl.specifiers[0],TokenKind::KW_AUTO))return false;
        const auto& x=decl.declarators[0];
        const auto* a=x.initializer;
        if(!iterator_name(x.declarator,false)||!a||a->kind!=InitializerKind::Assign||
           !a->arguments.empty()||!view_keyword(slot_unary(a->expression,TokenKind::OP_STAR),TokenKind::KW_THIS))
            return false;
        const auto* id=x.declarator->name->last().identifier;
        return id!=arg&&stream_adjust(body[1],op,id,arg)&&opt_id(inert_return(body[2]),id);
    }
    bool stream_body(const FunctionEntity* f,unsigned i) {
        using K=TokenKind;
        const auto* offset=stream_.offset->name;
        const auto* state=stream_.state->name;
        const auto& body=f->body->body->items;
        const auto* arg=f->scope->bindings?f->scope->bindings->name:nullptr;
        if(f->type->param_count&&(!arg||arg==offset||arg==state))return false;
        if(i==1) {
            const auto* init=f->body->ctor_initializer;
            if(!init||init->initializers.size!=1||!body.empty())return false;
            const auto& x=init->initializers[0];
            return !x.braced&&!x.pack&&!x.list&&x.arguments.size==1&&
                expected_param_name(x.name,offset)&&opt_id(x.arguments[0],arg);
        }
        if(body.size!=(i<5||i==9?1u:i<7?2u:3u))return false;
        if(i<=3)return opt_id(inert_return(body[0]),i==2?offset:state);
        if(i==4)return stream_adjust(body[0],K::OP_ASS,state,arg);
        const auto op=i%2?K::OP_PLUSASS:K::OP_MINUSASS;
        if(i<=6)return stream_adjust(body[0],op,offset,arg)&&opt_return_this(body[1]);
        if(i<=8)return stream_copy(body,op,arg);
        const auto* diff=expected_binary(inert_return(body[0]),K::OP_MINUS);
        return diff&&!diff->facts&&opt_id(diff->left,offset)&&opt_receiver(diff->right,offset,arg);
    }
    bool stream_method(const ClassEntity* c,const Decl* d,unsigned i) {
        using K=TokenKind;
        const unsigned argc=i==0||i==2||i==3?0:1;
        const auto* f=up_method(d,c->scope,argc,0,false,i!=0,false,i==0,false,false,false,false);
        if(!f||f->constructor!=(i<2)||f->destructor||f->conversion!=(i==2)||f->is_operator!=(i>=5)||
           f->is_explicit||!f->inline_member||f->constraint_predicate||
           f->type->function_cv!=((i==2||i==3||i>=7)?kConst:0))return false;
        const auto* t=f->type;
        const auto* r=t->element;
        if(argc) {
            const auto* a=t->params[0];
            if(i==9) {
                if(!same_type(alloc_pointee(a,true,true),c->type))return false;
            }else if(!same_type(a,(i==4?stream_.state:stream_.offset)->type))return false;
        }
        if(i<2||i==4) {
            if(!IsVoid(r)||(i==4&&f->name!=stream_.methods[3]->name))return false;
        }else if(i==2||i==3||i==9) {
            if(!same_type(r,(i==3?stream_.state:stream_.offset)->type))return false;
        }else if(!same_type(i<7?alloc_pointee(r,true):r,c->type))return false;
        if(i>=5&&f->operator_token!=(i==5?K::OP_PLUSASS:i==6?K::OP_MINUSASS:i==7?K::OP_PLUS:K::OP_MINUS))
            return false;
        if(i&&!stream_body(f,i))return false;
        stream_.methods[i]=f;
        return true;
    }
    bool stream_template(const TemplateDecl& t,const Scope* owner) {
        const auto* w=alloc_spec(t);
        if(!units_.position||stream_.primary||!w||w->members.size!=13||!slot_public(w->members[2])||
           owner!=units_.policy->owner)return false;
        const auto* c=inert_record_primary(t,owner,w,1,false,TokenKind::KW_CLASS,false,nullptr,true,true);
        if(!c||c!=units_.position->templ->pattern||!forwards_.pending_position(c)||
           c->member_count!=2||!c->members||!c->members->next||c->members->next->next||
           !c->not_aggregate||!c->user_declared_constructor||!c->templ->definition_ordinal||
           !isolated_at(owner,c->templ->definition_ordinal))return false;
        stream_.offset=stream_field(c,w->members[0],c->members,0);
        stream_.state=stream_field(c,w->members[1],c->members->next,1);
        if(!stream_.offset||!stream_.state)return false;
        auto* b=c->scope->bindings;
        if(!b||b->entity!=stream_.offset||!b->next||b->next->entity!=stream_.state)return false;
        b=b->next->next;
        for(unsigned i=0;i<10;++i,b=b->next)
            if(!b||!stream_method(c,w->members[3+i],i)||function(b)!=stream_.methods[i])return false;
        if(b)return false;
        stream_.primary=c;
        out_.lookup_identity_checks+=13;
        return true;
    }
    bool stream_alias(const AliasDecl& d,const Scope* owner) {
        const auto* c=stream_.primary;
        const auto* b=d.declared;
        if(!c||stream_.alias||!mb_.alias||!mb_.record||owner!=c->owner||d.attributes||!d.name||
           !b||!b->entity||b->kind!=BindingKind::TypeAlias||b->name!=d.name||b->declared_in!=owner||
           b->entity->kind!=EntityKind::Typedef||b->entity->owner!=owner||b->entity->name!=b->name||
           b->hidden||b->invisible||b->aligned_alias||b->dependent||b->introduced_by_using||
           !binding_identity(b)||!same_type(b->type,units_.position->type)||!same_type(b->entity->type,b->type)||
           b->ordinal<=c->templ->definition_ordinal||!isolated_at(owner,b->ordinal))return false;
        const auto* n=invocation_name(d.type);
        const auto* slot=graph_.names.find(owner,d.name);
        if(!slot||slot->type!=b||slot->tag||slot->value||slot->functions||!n||n->global||n->typename_keyword||
           n->dependent_qualifier||n->components.size!=1||!invoke_component(n->last(),1)||
           !invoke_tag(c,owner,n->last()))return false;
        const auto& a=n->last().arguments[0];
        const auto* local=graph_.names.find(owner,mb_.alias->name);
        const auto* st=local?local->type:nullptr;
        if(a.expression||a.pack||!expected_param_name(invocation_name(a.type),mb_.alias->name)||
           !st||st->entity!=mb_.alias->entity||st->ordinal>=b->ordinal||st->invisible||st->hidden||
           !st->introduced_by_using||st->declared_in!=owner||!same_type(st->type,mb_.record->type)||
           !same_type(units_.position->templ->arguments[0],mb_.record->type))return false;
        stream_.alias=b;
        ++out_.sdk_inert_type_alias_checks;
        return true;
    }
    bool stream_finish() {
        if(!stream_.primary)return true;
        const auto* uses=analyzer_.native_function_uses();
        if(!uses||!stream_.alias||!units_.position_seen)return false;
        auto owned=[&](const FunctionEntity* f){return f&&f->owner==stream_.primary->scope;};
        for(const auto* f:stream_.methods)if(!quiet_method(f)||!owned(f))return false;
        for(const auto& use:*uses)if(!step(UINT32_MAX)||owned(use.caller)||owned(use.target))return false;
        for(auto* v:analyzer_.demanded_variables())
            if(!v||!step(UINT32_MAX)||v->owner==stream_.primary->scope||stream_class(ClassOf(v->type)))return false;
        return true;
    }
