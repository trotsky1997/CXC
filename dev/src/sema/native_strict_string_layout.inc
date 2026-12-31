// SPDX-License-Identifier: Apache-2.0
// Inspect an existing LP64 char specialization. A layout describes
// storage, not a constructed object or a valid borrow.
    struct StringLayout {
        enum Field : unsigned {Bytes, Size, Capacity, Limit, Valid, Empty, Count};
        const ClassEntity* owner=nullptr;
        const VariableEntity* storage=nullptr;
        const VariableEntity* fields[Count]{};
        const VariableEntity* embedded=nullptr;
        unsigned measurements=0,requests=0,readers=0;
        bool checked=false;
    } narrow_layout_;
    bool string_cached_record(const ClassEntity* c,unsigned live,unsigned count) {
        return c&&c->layout==FactState::Done&&c->size==40&&c->alignment==8&&c->nvsize==live&&
            c->non_pod&&!c->contains_empty&&!c->contains_volatile&&!c->contains_volatile_or_union&&
            c->complete&&!c->empty&&!c->dynamic&&!c->polymorphic&&!c->virtuals&&!c->is_final&&
            !c->alignment_request&&!c->packed&&!c->pack&&!c->may_alias&&!c->members_initialized&&
            !c->member_initializer_active&&!c->base_count&&!c->bases&&!c->last_base&&
            c->scope&&c->scope->entity==c&&c->member_count==count&&c->last_member&&
            !c->last_member->next&&checked_type(c->type)&&c->type->target==target_model::Target::Linux;
    }
    const VariableEntity* string_layout_field(const ClassEntity* c,const DataMember* m,
                                              unsigned i,unsigned offset) {
        if(!m||m->ordinal!=i||m->offset!=8u*offset||!m->variable||m->variable->kind!=EntityKind::Variable||
           m->access!=Access::Private||m->packed||m->overlapping||m->bit_field||m->width||
           m->unit_offset||m->unit_bytes||m->unit_shared||m->unit_split||m->c_alignment||
           (i+1==c->member_count)!=(m==c->last_member))return nullptr;
        const auto* v=static_cast<const VariableEntity*>(m->variable);
        const auto* slot=v->name?graph_.names.find(c->scope,v->name):nullptr;
        const auto* b=slot?slot->value:nullptr;
        if(!b||b->kind!=BindingKind::Variable||b->entity!=v||b->name!=v->name||b->declared_in!=c->scope||
           b->hidden||b->invisible||b->introduced_by_using||b->access!=m->access||!binding_identity(b)||
           !v->member||v->owner!=c->scope||m!=v->data_member||v->is_static||v->is_thread_local||
           v->alignment_request||v->member_initializer||v->is_mutable||v->bit_field||v->constructor||
           v->asm_gpr||graph_.symbol_attributes(v)||graph_.asm_label(v)||!checked_type(v->type)||
           v->type->target!=target_model::Target::Linux||v->type->cv||!same_type(b->type,v->type))return nullptr;
        return v;
    }
    bool string_cached_layout(const ClassEntity* c) {
        auto& l=narrow_layout_;
        const auto* store=text_owner_.store;
        if(c->layout==FactState::NotStarted)return true;
        if(l.owner||!string_cached_record(c,40,1)||!string_cached_record(store,34,6))return false;
        const auto* v=string_layout_field(c,c->members,0,0);
        if(!v||v!=text_owner_.storage||!same_type(v->type,store->type))return false;
        constexpr unsigned offsets[]={0,8,16,24,32,33};
        auto* m=store->members;
        for(unsigned i=0;i<StringLayout::Count;++i,m=m->next) {
            if(!step(UINT32_MAX))return false;
            const auto* field=string_layout_field(store,m,i,offsets[i]);
            if(!field)return false;
            const auto* t=field->type;
            if(i==StringLayout::Bytes) {
                if(t->kind!=TypeKind::Pointer||!same_type(t->element,c->templ->arguments[0]))return false;
            }else if(i==StringLayout::Valid) {
                if(!pair_bool(t))return false;
            }else if(i==StringLayout::Empty) {
                if(!same_type(t,c->templ->arguments[0]))return false;
            }else if(!sc_word(t))return false;
            // End the last scalar at byte 34. Six tail bytes are padding.
            uint64_t size=0,alignment=0;
            const auto width=i<StringLayout::Valid?8u:1u;
            if(!analyzer_.object_layout(t,size,alignment)||size!=width||alignment!=width||
               offsets[i]+width!=(i+1==StringLayout::Count?34u:offsets[i+1]))return false;
            l.fields[i]=field;
        }
        if(m)return false;
        l.storage=v;l.owner=c;
        return true;
    }
    bool string_layout_name(const Name* n,bool& request) {
        const auto& s=text_owner_;
        if(!n||!s.alias||!s.narrow||n->typename_keyword||n->dependent_qualifier||n->components.size!=2||
           invoke_namespace(graph_.global,n->components[0])!=s.narrow->owner||!isolated_at(s.narrow->owner,0))
            return false;
        const auto& part=n->last();
        if(invoke_component(part,0)) {
            const auto* b=s.alias;
            const auto* slot=graph_.names.find(s.narrow->owner,part.identifier);
            return b->name==part.identifier&&slot&&slot->type&&slot->type->entity==b->entity&&
                slot->type->ordinal==b->ordinal&&!slot->type->introduced_by_using&&
                !slot->type->aligned_alias&&!slot->type->hidden&&!slot->type->invisible&&
                !slot->tag&&!slot->value&&!slot->functions&&same_type(slot->type->type,s.narrow->type);
        }
        request=true;
        return invoke_component(part,1)&&invoke_tag(s.primary,s.narrow->owner,part)&&
            string_char_argument(part.arguments[0],s.narrow->templ->arguments[0]);
    }
    bool string_layout_test(const Expr* test,unsigned& requests) {
        const auto* cmp=expected_binary(test,TokenKind::OP_EQ);
        if(!cmp||test!=cmp||cmp->alternative||!plain_prvalue(cmp)||cmp->facts->flags||
           !pair_bool(cmp->facts->type))return false;
        const auto* x=cmp->left;
        if(!plain_prvalue(x)||x->facts->flags!=kSpecializationQuery||!sc_word(x->facts->type)||
           !pair_conversion(x,LvalueTransform::None,false))return false;
        const TypeId* id=nullptr;
        const bool size=x->kind==ExprKind::Sizeof;
        if(size) {
            const auto& q=static_cast<const SizeofExpr&>(*x);
            if(q.operand)return false;
            id=q.type;
        }else {
            if(x->kind!=ExprKind::TypeTrait)return false;
            const auto& q=static_cast<const TypeTraitExpr&>(*x);
            if(q.keyword!=TokenKind::KW_ALIGNOF||q.operand||q.c_standard_alignof)return false;
            id=q.type;
        }
        bool request=false;
        const auto* c=narrow_layout_.owner;
        const auto bytes=size?c->size:c->alignment;
        const auto* q=graph_.expected_alternative_observations.layout(x);
        if(!q||q->owner!=c||!same_type(q->operand,c->type)||!same_type(q->result,x->facts->type)||
           q->bits!=bytes||x->facts->value!=bytes||!sc_number(cmp->right,bytes)||
           !int32(cmp->right->facts->type)||!string_layout_name(invocation_name(id),request))return false;
        requests+=request;
        return true;
    }
    bool string_layout_assertion(const StaticAssertDecl& d,const Scope* home) {
        auto& l=narrow_layout_;
        if(!l.owner||home!=graph_.global||!d.condition||d.user_defined_message||d.has_message||
           d.condition->kind!=ExprKind::Binary||!step(d.location))return false;
        const auto* both=expected_binary(d.condition,TokenKind::OP_LAND);
        unsigned calls=0;
        if(both) {
            if(both!=d.condition||both->alternative||!plain_prvalue(both)||both->facts->flags||
               !pair_bool(both->facts->type)||!string_layout_test(both->left,calls)||
               !string_layout_test(both->right,calls))return false;
        }else if(!string_layout_test(d.condition,calls))return false;
        // Repeated explicit specialization requests share a saturating
        // cache counter with two library declarations. Reject overflow.
        const unsigned count=both?2u:1u;
        if(l.measurements+count>256||l.requests+calls>252)return false;
        l.measurements+=count;l.requests+=calls;
        out_.lookup_identity_checks+=count;
        out_.constant_value_checks+=count;
        return true;
    }
    // A completed ordinary record containing an actual by-value string
    // independently needs its full layout. Check only that dependency.
    // The parent declaration and every use still go to their own checks.
    void observe_string_member(const ClassDecl& d,const Scope* home) {
        auto& l=narrow_layout_;
        if(!l.owner||l.embedded||!home||home->kind!=ScopeKind::Namespace||
           d.specifier.kind!=DeclSpecKind::Class)return;
        const auto* w=d.specifier.class_specifier;
        if(!w||!plain_name(w->name)||w->name->qualified()||w->name->typename_keyword||
           (w->key!=TokenKind::KW_CLASS&&w->key!=TokenKind::KW_STRUCT)||w->members.size>512)return;
        const auto* e=graph_.names.find(home,w->name->last().identifier);
        const auto* tag=e&&e->type==e->tag&&!e->value&&!e->functions?e->tag:nullptr;
        if(!tag||tag->kind!=BindingKind::Type||!tag->entity||tag->entity->kind!=EntityKind::Class||
           tag->hidden||tag->invisible||tag->introduced_by_using||tag->declared_in!=home)return;
        const auto* c=static_cast<const ClassEntity*>(tag->entity);
        if(c->layout!=FactState::Done||!c->complete||c->key!=w->key||c->templ||c->packed||c->pack||
           c->alignment<8||c->alignment%8||c->size<40||c->size%c->alignment||c->owner!=home||
           c->member_count>256||!c->scope||c->scope->entity!=c||!c->type||
           c->type->target!=target_model::Target::Linux||!isolated_at(home,tag->ordinal))return;
        unsigned i=0;
        for(auto* m=c->members;m;m=m->next,++i) {
            if(i>=c->member_count||!step(d.location)||m->ordinal!=i||!m->variable||
               m->variable->kind!=EntityKind::Variable)return;
            const auto* v=static_cast<const VariableEntity*>(m->variable);
            if(v->type!=l.owner->type||m->packed||m->overlapping||m->bit_field||m->offset%64||
               m->offset/8>c->size-40||v->data_member!=m||v->owner!=c->scope||!v->member||v->is_static)continue;
            for(const auto* decl:w->members) {
                if(!decl||!step(decl->location))return;
                if(decl->kind!=DeclKind::Simple)continue;
                const auto& simple=static_cast<const SimpleDecl&>(*decl);
                if(simple.declarators.size!=1||simple.specifiers.size!=1||
                   simple.specifiers[0].kind!=DeclSpecKind::Name)continue;
                const auto* b=simple.declarators[0].declared;
                if(!b||b->entity!=v)continue;
                bool extra=false;
                if(slot_field(c,decl,m,m->access)!=v||!string_layout_name(simple.specifiers[0].name,extra)||extra||
                   !binding_identity(tag)||!same_type(c->type,tag->type))return;
                l.embedded=v;
                return;
            }
        }
    }
    bool string_const_ref(const Type* ref) const {
        const auto* c=text_owner_.narrow;
        return c&&ref&&ref->kind==TypeKind::LValueReference&&ref->target==target_model::Target::Linux&&
            !ref->cv&&ref->element&&ref->element->cv==kConst&&ref->element->unqualified==c->type&&
            ClassOf(ref->element)==c;
    }
    // Reserved for a separately proved active signature. A const reference
    // alone does not authorize a call. No current declaration invokes this.
    bool string_readonly_request(const Type* ref) {
        auto& l=narrow_layout_;
        const auto* c=text_owner_.narrow;
        if(l.checked||l.readers>=16||!string_const_ref(ref)||!checked_type(ref))return false;
        if(!l.owner) {
            uint64_t size=0,alignment=0;
            if(c->layout!=FactState::NotStarted||!analyzer_.object_layout(c->type,size,alignment)||
               size!=40||alignment!=8||!string_cached_layout(c))return false;
        }
        if(l.owner!=c)return false;
        ++l.readers;
        return true;
    }
    const StringLayout* string_readonly_layout(const Type* ref) const {
        const auto& l=narrow_layout_;
        return l.owner&&l.checked&&l.readers&&text_owner_.closed&&string_const_ref(ref)?&l:nullptr;
    }
    // Width alone cannot distinguish size, capacity and limit. Match those
    // slots to the typed returns of the actual services, including both
    // branches of the non-owning const byte-pointer projection.
    const Expr* string_reader(const FunctionEntity* f,const ClassEntity* c) {
        if(!f||f->owner!=c->scope||!f->has_implicit_object()||f->is_static||f->is_virtual||
           !f->nothrow||!f->type||f->type->function_cv!=kConst||f->type->param_count||
           !f->body||!f->body->body||f->body->body->items.size!=1||
           !step(f->definition_location))return nullptr;
        return inert_return(f->body->body->items[0]);
    }
    bool string_layout_id(const Expr* e,const VariableEntity* field,unsigned flags=kImplicitThis) {
        const auto* f=e?e->facts:nullptr;
        return f&&e->kind==ExprKind::Id&&unqualified_id(e,field->name)&&f->entity==field&&
            f->category==ValueCategory::LValue&&f->flags==flags&&f->type&&f->type->cv==kConst&&
            same_type(f->type->unqualified,field->type);
    }
    bool string_read_chain(unsigned slot,const FunctionEntity* target) {
        const auto& s=text_owner_;
        const auto* outer=s.methods[slot];
        const auto* x=string_reader(outer,s.narrow);
        const unsigned template_flags=kDependentUse|kValueDependentUse;
        if(!x||x->kind!=ExprKind::Call||!x->facts||!s.expressions.contains(x)||!target||
           x->facts->flags!=(template_flags|kDirectCall)||writer_selected(x)!=target||
           x->facts->category!=ValueCategory::PRValue||!same_type(x->facts->type,target->type->element)||
           !same_type(outer->type->element,target->type->element)||!pair_conversion(x,LvalueTransform::None,true))
            return false;
        const auto& call=static_cast<const CallExpr&>(*x);
        if(!call.arguments.empty()||!call.callee||call.callee->kind!=ExprKind::Member)return false;
        const auto* m=static_cast<const MemberExpr*>(call.callee);
        const auto* f=m->facts;
        const auto* cv=f?f->conversion:nullptr;
        return f&&f->entity==target&&f->flags==(template_flags|kBoundMember)&&
            m->op==TokenKind::OP_DOT&&expected_param_name(m->member,target->name)&&
            string_layout_id(m->base,s.storage,template_flags|kImplicitThis)&&!m->base->facts->conversion&&
            cv&&cv->form==ConversionForm::Reference&&cv->implicit_object&&!cv->temporary&&
            !cv->constructor&&!cv->ambiguous&&!cv->argument&&!cv->after&&
            same_type(cv->result,m->base->facts->type);
    }
    bool string_layout_services() {
        using P=StringPlan;
        const auto& s=text_owner_;
        const auto& l=narrow_layout_;
        if(!s.verified||!s.store||s.storage!=l.storage)return false;
        constexpr unsigned slots[]={P::StoreSize,P::StoreCapacity,P::StoreLimit,P::StoreSize-1};
        constexpr unsigned observers[]={44,46,47};
        for(unsigned i=0;i<4;++i) {
            const auto* v=l.fields[i+StringLayout::Size];
            const auto* f=s.services[slots[i]];
            const auto* x=string_reader(f,s.store);
            if(!string_layout_id(x,v)||!same_type(f->type->element,v->type))return false;
            const auto* cv=x->facts->conversion;
            if(!pair_standard(cv)||!cv->initialization||cv->first!=LvalueTransform::LvalueToRvalue||
               cv->second!=ValueConversion::None||!same_type(cv->target,v->type)||!same_type(cv->result,v->type)||
               (i<3&&!string_read_chain(observers[i],f)))return false;
        }
        const auto* f=s.services[P::StoreReadData];
        const auto* x=string_reader(f,s.store);
        if(!x||x->kind!=ExprKind::Conditional||!plain_prvalue(x)||x->facts->flags||
           !same_type(x->facts->type,f->type->element)||!search_type(x->facts->type,SearchType::Read)||
           !pair_conversion(x,LvalueTransform::None,true)||!string_read_chain(42,f))return false;
        const auto& q=static_cast<const ConditionalExpr&>(*x);
        const auto* bytes=l.fields[StringLayout::Bytes];
        if(!string_layout_id(q.condition,bytes)||!string_layout_id(q.then_expr,bytes)||
           !q.else_expr||q.else_expr->kind!=ExprKind::Unary||!plain_prvalue(q.else_expr)||
           q.else_expr->facts->flags||!same_type(q.else_expr->facts->type,x->facts->type))return false;
        const auto* a=q.condition->facts->conversion;
        const auto* b=q.then_expr->facts->conversion;
        const auto& u=static_cast<const UnaryExpr&>(*q.else_expr);
        return pair_standard(a)&&a->first==LvalueTransform::LvalueToRvalue&&
            a->second==ValueConversion::PointerBoolean&&pair_bool(a->result)&&
            b&&b->form==ConversionForm::Standard&&b->first==LvalueTransform::LvalueToRvalue&&
            b->second==ValueConversion::None&&b->qualification&&!b->after&&!b->constructor&&
            !b->ambiguous&&!b->temporary&&same_type(b->result,x->facts->type)&&
            u.op==TokenKind::OP_AMP&&!u.alternative&&string_layout_id(u.operand,l.fields[StringLayout::Empty])&&
            !u.operand->facts->conversion;
    }
    bool string_layout_finish() {
        auto& l=narrow_layout_;
        if(!l.owner)return text_owner_.narrow->layout==FactState::NotStarted;
        if(l.owner!=text_owner_.narrow||(!l.measurements&&!l.embedded&&!l.readers)||l.checked||
           !string_layout_services())return false;
        l.checked=true;
        return true;
    }
