// SPDX-License-Identifier: Apache-2.0
// Input projection through two different incomplete two-argument stream
// families. One supplies the borrowed buffer, the other the source. All
// member accesses stay dependent and all three formations are counted.
    bool cursor_stream_type(CursorFrame& a,const Name* n,const Type* t,unsigned role,bool initial) {
        if(!n||n->global||n->typename_keyword||n->components.size!=1||!invoke_component(n->last(),2)||
           !selector_written_type_arg(n->last().arguments[0],a.first())||
           !selector_written_type_arg(n->last().arguments[1],a.policy)||!checked_type(t)||t->kind!=TypeKind::Class||t->cv)
            return false;
        const auto* cls=ClassOf(t);
        const auto* f=cls?cls->templ:nullptr;
        if(!f||!f->pattern||!streams_.heads.contains(f->pattern)||!invoke_tag(f->pattern,cursors_.api,n->last())||
           !record_form_identity(f->pattern,cls,true)||!element_lookup(a.cls->scope,cursors_.api,f->pattern->name,n->location,a.point)||
           !same_type(f->arguments[0],a.unit())||!same_type(f->arguments[1],a.head->parameters[1]->type)||
           f->pattern->templ->head->count!=2||f->definition_parameters)return false;
        auto& selected=cursors_.streams[role];
        if(!initial)return selected==cls;
        if(selected||cursors_.streams[1-role]==cls||f->specialization_location!=n->last().location)return false;
        selected=cls;
        return true;
    }
    bool cursor_proxy(CursorFrame& outer,const Decl* d) {
        using K=TokenKind;using T=CursorType;using X=CursorOp;
        if(!d||d->kind!=DeclKind::Class)return false;
        const auto& spec=static_cast<const ClassDecl&>(*d).specifier;
        const auto* w=spec.kind==DeclSpecKind::Class?spec.class_specifier:nullptr;
        if(!w||!plain_name(w->name)||w->name->qualified()||w->key!=K::KW_CLASS||w->members.size!=4||
           w->has_base_clause||!w->bases.empty()||w->attributes||w->storage||w->pack||w->final)return false;
        const auto* owner=outer.cls->scope;
        const auto* slot=graph_.names.find(owner,w->name->last().identifier);
        const auto* b=slot?slot->tag:nullptr;
        if(!b||b!=slot->type||slot->value||slot->functions||b->declared_in!=owner||b->hidden||b->invisible||
           b->introduced_by_using||b->access!=Access::Private||!b->entity||b->entity->kind!=EntityKind::Class)return false;
        const auto* c=static_cast<const ClassEntity*>(b->entity);
        if(!c->templ||c->templ->role!=TemplateRole::Pattern||c->templ->definition!=w||c->owner!=owner||
           c->name!=b->name||!c->scope||c->scope->parent!=owner||c->scope->entity!=c||c->scope->directives||
           c->layout!=FactState::NotStarted||!c->complete||c->bases||c->base_count||c->member_count!=1||
           c->alignment_request||c->packed||c->pack||c->may_alias||c->dynamic||c->polymorphic||!same_type(c->type,b->type))
            return false;
        CursorFrame a{Cursors::Proxy,c,outer.head,c->scope};
        a.point=outer.point;
        const auto& m=w->members;
        if(!cursor_field(a,m[0],0,Access::Private)||!cursor_access(m[1],K::KW_PUBLIC)||
           !cursor_signature(a,m[2],CursorRegular|CursorExplicit,K::KW_VOID,T::None,T::Unit)||
           !cursor_init(a,m[2],{X::First})||!cursor_signature(a,m[3],CursorRegular|CursorConst,K::OP_STAR,T::Unit)||
           !cursor_short(a,m[3],{X::Current}))return false;
        cursors_.types[Cursors::Proxy]=c;
        return true;
    }
    bool cursor_input(CursorFrame& a,const Decl* const* m) {
        using T=CursorType;using K=TokenKind;using X=CursorOp;
        const auto& policy=streams_.policy[0];
        const auto* h=a.head;
        const auto* n=h->defaults?invocation_name(h->defaults[1]):nullptr;
        if(!policy.primary||!policy.dependent||!n||n->global||n->typename_keyword||n->components.size!=1||
           !invoke_component(n->last(),1)||!invoke_tag(policy.primary,cursors_.api,n->last())||
           !selector_written_type_arg(n->last().arguments[0],a.first())||!h->default_scopes||
           h->default_scopes[1]!=h->parameters[0]->owner||NativeStrictTemplateAudit::default_point(analyzer_,h,1)||
           NativeStrictTemplateAudit::default_class(analyzer_,h,1)!=policy.dependent||
           !same_type(policy.dependent->templ->arguments[0],a.unit()))return false;
        a.policy=h->parameters[1]->name;
        cursors_.policy=policy.dependent;
        if(!cursor_field(a,m[0],0,Access::Private)||
           !cursor_signature(a,m[1],CursorRegular|CursorPrivate|CursorConst,K::KW_VOID,T::Boolean))return false;
        a.read=a.prev;
        if(!cursor_short(a,m[1],{X::Or,X::Not,X::Current,X::Test,X::Peek,X::Eof})||
           !cursor_proxy(a,m[2])||!cursor_access(m[3],K::KW_PUBLIC))return false;
        a.from=a.cls->scope;
        for(unsigned i=0;i<10;++i) {
            const auto* d=cursor_alias(a,m[4+i],i==8?7:i==9?8:i==7?9:i);
            if(!d)return false;
            const auto* x=cursor_alias_name(*d);
            const auto* type=d->declared->type;
            if(!i) {
                if(!cursor_category(a,x,3)||!same_type(type,cursor_import(a,x->last().identifier)->type))return false;
            }else if(i==2||i==7) {
                if(!plain_name(x)||x->components.size!=2||!cursor_role(a,i==2?0:1,x->last().identifier)||
                   !cursor_nested(x,a.policy,x->last().identifier,type,h->parameters[1]->type))return false;
            }else if(i==3) {
                if(!selector_void_default(d->type)||!IsVoid(type)||type->cv)return false;
            }else if(i>=8) {
                if(!cursor_stream_type(a,x,type,i-8,i==9))return false;
            }else if(!expected_param_name(x,i==6?a.policy:a.first())||!same_type(type,h->parameters[i==6]->type))return false;
        }
        const unsigned rc=CursorRegular|CursorConst;
        if(!cursor_signature(a,m[14],CursorSafe|CursorDefault,K::KW_VOID,T::None)||
           !cursor_signature(a,m[15],CursorRegular|CursorSafe,K::KW_VOID,T::None,T::Stream)||
           !cursor_init(a,m[15],{X::Buffer})||
           !cursor_signature(a,m[16],CursorRegular|CursorSafe,K::KW_VOID,T::None,T::Buffer)||
           !cursor_init(a,m[16],{X::First})||
           !cursor_signature(a,m[17],rc,K::OP_STAR,T::Unit)||!cursor_short(a,m[17],{X::Convert,X::Peek})||
           !cursor_signature(a,m[18],CursorRegular,K::OP_INC,T::SelfRef))return false;
        const auto& next=cursor_body(m[18]);
        if(next.size!=2||!cursor_tree(a,cursor_stmt(next[0]),{X::Take})||!cursor_tree(a,cursor_return(next[1]),{X::Self})||
           !cursor_signature(a,m[19],CursorRegular,K::OP_INC,T::Proxy,T::Int)||
           !cursor_short(a,m[19],{X::NewProxy,X::Convert,X::Take})||
           !cursor_signature(a,m[20],rc,K::KW_VOID,T::Boolean,T::Other)||
           !cursor_short(a,m[20],{X::Eq,X::Ended,X::PeerEnded}))return false;
        a.equality=a.prev;
        return cursor_signature(a,m[21],rc,K::OP_EQ,T::Boolean,T::Other)&&cursor_short(a,m[21],{X::Compare,X::First})&&
            cursor_signature(a,m[22],rc,K::OP_NE,T::Boolean,T::Other)&&cursor_short(a,m[22],{X::Not,X::Compare,X::First});
    }
