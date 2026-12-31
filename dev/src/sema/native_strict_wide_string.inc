// SPDX-License-Identifier: Apache-2.0
// Non-emitted, owning code-unit containers. Prove the partial definition,
// its dependent guards and policy references before accounting for each
// public alias. A key licenses its declared type only, never completion,
// allocation, conversion, an element access, or execution of any body.
    struct WideOwner {
        const ClassEntity *pattern=nullptr,*view=nullptr,*same=nullptr;
        const TemplateParameterEntity* unit=nullptr;
        const Binding* aliases[9]{};
        const Binding* fields[4]{};
        struct Alias {
            const ClassEntity *type=nullptr,*allocator=nullptr,*policy=nullptr;
            unsigned keys=0;
        } entries[5];
        struct Method {
            const FunctionEntity* fn=nullptr;
            const Identifier *a=nullptr,*b=nullptr,*source=nullptr;
        } methods[60];
        const ClassEntity* guards[5]{};
        unsigned guard_keys=0,view_keys=0,allocator_keys=0;
        bool checked=false;
    } wide_owner_;
    static bool wide_string_form(const ClassEntity* c,const ClassEntity* primary,unsigned count,bool dep=false,
                                 bool shared_allocator=false) {
        const auto* f=c?c->templ:nullptr;
        return primary&&f&&f->role==TemplateRole::Specialization&&f->pattern==primary&&
            f->argument_count==count&&f->arguments&&f->dependent==dep&&(!f->dependent_repeats||shared_allocator)&&
            !f->definition&&!f->definition_parameters&&!f->explicit_specialization&&!f->explicit_instantiation&&
            !f->extern_instantiation&&!f->partial&&!f->alias_stand_in&&!f->partials&&!f->next_partial&&
            !f->partial_positions&&!f->head&&!f->primary_arguments&&f->definition_state==FactState::NotStarted&&
            c->owner==primary->owner&&c->key==primary->key&&c->name==primary->name&&!c->scope&&!c->complete&&
            c->layout==FactState::NotStarted&&c->type&&!c->type->cv&&c->type->kind==TypeKind::Class&&
            ClassOf(c->type)==c&&c->type->target==target_model::Target::Linux;
    }
    bool wide_string_allocator(const ClassEntity* c) const {
        if(!c||!wide_owner_.pattern)return false;
        for(const auto& row:wide_owner_.entries)if(row.allocator==c)return true;
        return false;
    }
    bool wide_string_type(const Entity* e) const {
        if(!e||!wide_owner_.checked)return false;
        for(const auto& row:wide_owner_.entries)if(row.type==e)return true;
        return false;
    }
    bool wide_string_view(const Entity* e) const {
        return e&&e==wide_owner_.view;
    }
    unsigned wide_string_requests(const ClassEntity* c) const {
        if(!c||!wide_owner_.checked)return 0;
        // The partial head, the policy alias and the default used by the
        // dependent view. The allocator occurs in the first two only.
        if(c==views_.dependent)return 3;
        if(c==text_owner_.dependent_allocator)return 2;
        for(const auto& row:wide_owner_.entries)if(row.policy==c)return 1;
        return 0;
    }
    bool wide_string_alias(const AliasDecl& d,const Scope* home) {
        const auto* family=text_owner_.primary;
        const auto* b=d.declared;
        const auto* n=invocation_name(d.type);
        if(!wide_owner_.checked||!family||home!=family->owner||d.attributes||!d.name||!b||
           !n||n->components.size!=1||n->global||n->typename_keyword||n->dependent_qualifier||
           !invoke_tag(family,home,n->last())||b->kind!=BindingKind::TypeAlias||b->dependent||
           b->declared_in!=home||b->name!=d.name||b->aligned_alias||!b->entity||!binding_identity(b)||
           b->hidden||b->invisible||b->introduced_by_using||b->entity->kind!=EntityKind::Typedef||
           b->entity->owner!=home||b->entity->name!=b->name||!isolated_at(home,b->ordinal)||
           !checked_type(b->type)||b->type->cv||b->type->kind!=TypeKind::Class||
           !same_type(b->type,b->entity->type))return false;
        const auto* entry=graph_.names.find(home,d.name);
        const int i=unit_argument(n->last());
        const auto* c=ClassOf(b->type);
        if(i<1||!entry||entry->type!=b||entry->tag||entry->value||entry->functions||
           wide_owner_.entries[i].type||!wide_string_form(c,family,3)||!same_type(c->type,b->type)||
           c->templ->specialization_location!=n->last().location||!step(d.location))return false;
        const auto* args=c->templ->arguments;
        if(!checked_type(args[0])||args[0]->cv||args[0]->kind!=TypeKind::Fundamental||
           args[0]->target!=target_model::Target::Linux||unit_slot(args[0]->fundamental)!=i||
           !checked_type(args[1])||args[1]->cv||args[1]->kind!=TypeKind::Class||
           !checked_type(args[2])||args[2]->cv||args[2]->kind!=TypeKind::Class)return false;
        const auto* policy=ClassOf(args[1]);
        const auto* alloc=ClassOf(args[2]);
        if(!units_.roles[i].written||!policy||!policy->templ||!policy->templ->explicit_specialization||
           policy!=analyzer_.existing_unary_class_specialization(units_.policy,args[0])||
           !same_type(policy->type,args[1])||!wide_string_form(alloc,alloc_.type,1,false,i==1)||
           alloc!=analyzer_.existing_unary_class_specialization(alloc_.type,args[0])||
           !same_type(alloc->type,args[2])||!same_type(alloc->templ->arguments[0],args[0])||
           alloc->templ->specialization_location||NativeStrictTemplateAudit::existing_family(analyzer_,family,args,3)!=c)
            return false;
        wide_owner_.entries[i]={c,alloc,policy};
        ++out_.sdk_inert_type_alias_checks;
        return true;
    }
    static bool wide_string_keys(const SpecializationKey& key,const ClassEntity* c,unsigned& hits) {
        const auto* f=c->templ;
        if(!key.count||!key.arguments||key.primary!=f->pattern||key.arguments[0]!=f->arguments[0]||
           (key.count!=1&&key.count!=f->argument_count)||
           (key.count==1)==(key.arguments==f->arguments))return false;
        const unsigned bit=key.count==1?1:2;
        if(hits&bit)return false;
        hits|=bit;
        return true;
    }
    bool wide_string_instance(const SpecializationKey& key,const Entity* e) {
        auto& w=wide_owner_;
        if(!w.checked)return true;
        if(!key.primary||!e)return false;
        if(wide_string_view(e))return wide_string_keys(key,w.view,w.view_keys);
        if(e->kind==EntityKind::Function||key.primary->kind==EntityKind::Function) {
            for(unsigned i:{20u,26u}) {
                const auto* method=w.methods[i].fn;
                if(e==method||key.primary==method)return false;
                if(e->kind==EntityKind::Function) {
                    const auto* f=static_cast<const FunctionEntity*>(e);
                    if(f->primary==method||PatternOf(f)==method)return false;
                }
            }
            return true;
        }
        if(key.primary!=text_owner_.primary&&key.primary!=alloc_.type&&key.primary!=w.same)return true;
        for(unsigned i=1;i<5;++i) {
            auto& row=w.entries[i];
            if(e==row.type)return wide_string_keys(key,row.type,row.keys);
            if(e==row.allocator) {
                if(key.primary!=alloc_.type||key.count!=1||key.arguments!=row.allocator->templ->arguments||
                   (w.allocator_keys&(1u<<i)))return false;
                w.allocator_keys|=1u<<i;
                return true;
            }
            if(e==w.guards[i]) {
                if(key.primary!=w.same||key.count!=2||key.arguments!=w.guards[i]->templ->arguments||
                   (w.guard_keys&(1u<<i)))return false;
                w.guard_keys|=1u<<i;
                return true;
            }
        }
        // The narrow and dependent keys are independently reconciled by
        // their original owners. No other concrete code unit is permitted.
        if(key.primary!=w.same&&key.count&&key.arguments&&key.arguments[0]&&key.arguments[0]->kind==TypeKind::Fundamental&&
           unit_slot(key.arguments[0]->fundamental)>0)return false;
        return true;
    }
    bool wide_string_finish() {
        const auto& w=wide_owner_;
        if(!w.pattern)return true;
        if(!w.checked||w.view_keys!=3||w.allocator_keys!=30||w.guard_keys!=30)return false;
        for(unsigned i=1;i<5;++i)if(w.entries[i].keys!=3||!w.entries[i].type||
            !w.entries[i].policy||!w.entries[i].allocator)return false;
        return true;
    }
    bool wide_string_guard(const Decl* item) {
        using K=TokenKind;
        auto& w=wide_owner_;
        const auto* e=alloc_condition(item);
        const auto* ns=allocator_rt();
        if(!e||!static_cast<const StaticAssertDecl*>(item)->has_message||!ns)return false;
        const auto point=w.pattern->templ->definition_ordinal;
        constexpr K tokens[]={K::KW_CHAR,K::KW_WCHAR_T,K::KW_CHAR16_T,K::KW_CHAR32_T,K::KW_CHAR8_T};
        constexpr FundamentalType kinds[]={FundamentalType::Char,FundamentalType::WcharT,FundamentalType::Char16T,
                                            FundamentalType::Char32T,FundamentalType::Char8T};
        for(unsigned i=4;i;--i) {
            const auto* either=i>1?iterator_binary(e,K::OP_LOR):nullptr;
            if(i>1&&!either)return false;
            const auto* n=expected_id(either?either->right:e);
            if(!n||!point||!element_namespace(w.pattern->scope,n,ns,2,2,point)||
               !invoke_component(n->last(),0)||!invoke_component(n->components[2],2))return false;
            const auto& part=n->components[2];
            const auto* pred=alloc_tag(ns,part.identifier);
            const auto* base=same_type_base(pred,false);
            const auto& arg=part.arguments[1];
            if(!base||!same_type_patterns_.contains(pred)||!same_type_patterns_.at(pred).partial||
               (w.same&&w.same!=pred)||!invoke_tag(pred,ns,part)||
               n->last().identifier!=trivial_copy_value_member(base->templ->pattern)||
               !selector_written_type_arg(part.arguments[0],w.unit->name)||arg.pack||arg.expression||
               !arg.type||arg.type->specifiers.size!=1||!selector_empty_declarator(arg.type->declarator)||
               !search_word(arg.type->specifiers[0],tokens[i]))return false;
            const auto* policy=units_.roles[i].written;
            if(!policy||!policy->name||unit_argument(policy->name->last())!=int(i))return false;
            const auto* view=views_.entries[i].instance;
            if(!view||!view->templ||!view->templ->arguments)return false;
            const auto* value=view->templ->arguments[0];
            if(!float_fundamental(value,kinds[i]))return false;
            const Type* args[]={w.unit->type->canonical,value};
            const auto* found=NativeStrictTemplateAudit::existing_family(analyzer_,pred,args,2);
            const auto* c=found&&found->kind==EntityKind::Class?static_cast<const ClassEntity*>(found):nullptr;
            if(!wide_string_form(c,pred,2,true)||c->templ->specialization_location!=part.location||
               !same_type(c->templ->arguments[0],w.unit->type)||!same_type(c->templ->arguments[1],value))return false;
            w.same=pred;
            w.guards[i]=c;
            if(either)e=either->left;
        }
        return true;
    }
    bool wide_alias_target(const AliasDecl& d,const Binding* b,unsigned i) {
        using K=TokenKind;
        const auto& w=wide_owner_;
        const auto* t=d.type;
        const auto* unit=w.unit;
        if(!checked_type(b->type)||!same_type(b->type,b->entity->type)||b->type->cv)return false;
        if(i==0)return expected_param_name(invocation_name(t),unit->name)&&same_type(b->type,unit->type);
        if(i<=2) {
            const auto* n=invocation_name(t);
            return n&&!n->global&&!n->dependent_qualifier&&!n->typename_keyword&&n->components.size==1&&
                invoke_component(n->last(),1)&&invoke_tag(i==1?units_.policy:alloc_.type,w.pattern->owner,n->last())&&
                selector_written_type_arg(n->last().arguments[0],unit->name)&&
                same_type(b->type,w.pattern->templ->arguments[i]);
        }
        if(i<=4)return t->specifiers.size==1&&selector_empty_declarator(t->declarator)&&
            view_width(t->specifiers[0],b->type,i==4);
        const bool ref=i>=7,con=i%2==0;
        return t->specifiers.size==1u+con&&(!con||search_word(t->specifiers[0],K::KW_CONST))&&
            view_named(t->specifiers[con],unit->name)&&same_type(alloc_pointee(b->type,ref,con),unit->type)&&
            cast_reference_declarator(t->declarator,ref?K::OP_AMP:K::OP_STAR,true,false);
    }
    bool wide_field(const Decl* item,const Binding* b,const DataMember* m,unsigned position) {
        using K=TokenKind;
        const auto& w=wide_owner_;
        const auto* scope=w.pattern->scope;
        const auto* v=b&&b->entity&&b->entity->kind==EntityKind::Variable?
            static_cast<const VariableEntity*>(b->entity):nullptr;
        const bool limit=position==4;
        if(!v||!v->name||!item||item->kind!=DeclKind::Simple||b->name!=v->name||
           b->declared_in!=scope||v->owner!=scope||b->kind!=BindingKind::Variable||
           b->hidden||b->invisible||b->introduced_by_using||!binding_identity(b)||!checked_type(v->type)||
           !same_type(v->type,b->type)||v->is_static!=limit||v->is_constexpr!=limit||v->member==limit||
           b->access!=(limit?Access::Public:Access::Private)||v->is_thread_local||v->is_mutable||v->is_extern||
           v->bit_field||v->alignment_request||v->constructor||v->asm_gpr||v->structured_binding||
           graph_.symbol_attributes(v)||graph_.asm_label(v))return false;
        const auto& d=static_cast<const SimpleDecl&>(*item);
        if(d.declarators.size!=1||d.specifiers.size!=(limit?3u:1u)||d.attributes||d.decomposition)return false;
        const auto& x=d.declarators[0];
        const auto* init=x.initializer;
        const auto* e=init?init->expression:nullptr;
        const auto* a=x.declarator;
        const auto* lookup=graph_.names.find(scope,b->name);
        if(!lookup||lookup->value!=b||lookup->type||lookup->functions||b!=x.declared||!a||
           !expected_param_name(a->name,b->name)||!init||!init->arguments.empty()||v->member_initializer!=init||
           init->kind!=(position==3?InitializerKind::Braced:InitializerKind::Assign)||!e||e->facts)return false;
        if(limit) {
            if(!probe_name(a,b,scope,false)||!search_word(d.specifiers[0],K::KW_STATIC)||
               !search_word(d.specifiers[1],K::KW_CONSTEXPR)||!view_named(d.specifiers[2],w.aliases[3]->name)||
               v->type->cv!=kConst||!same_type(v->type->unqualified,views_.width)||e->kind!=ExprKind::Cast)return false;
            const auto& cast=static_cast<const CastExpr&>(*e);
            const auto* neg=cast.operand&&cast.operand->kind==ExprKind::Unary?
                static_cast<const UnaryExpr*>(cast.operand):nullptr;
            return cast.cast==K::KW_STATIC_CAST&&expected_param_name(invocation_name(cast.type),w.aliases[3]->name)&&
                neg&&!neg->facts&&neg->op==K::OP_MINUS&&!neg->alternative&&iterator_literal(neg->operand,"1");
        }
        if(!m||m->variable!=v||m->access!=Access::Private||m->bit_field||m->overlapping||m->packed||
           m->offset||m->ordinal!=position||v->data_member!=m||v->type->cv)return false;
        if(!position)return cast_reference_declarator(a,K::OP_STAR,false,false)&&
            view_named(d.specifiers[0],w.unit->name)&&same_type(v->type,w.aliases[5]->type)&&
            view_keyword(e,K::KW_NULLPTR);
        if(!probe_name(a,b,scope,false))return false;
        if(position<3)return view_width(d.specifiers[0],v->type)&&iterator_literal(e,"0");
        return !m->next&&view_named(d.specifiers[0],w.unit->name)&&same_type(v->type,w.unit->type)&&
            e->kind==ExprKind::BracedInit&&static_cast<const BracedInitList*>(e)->elements.empty();
    }
    bool wide_string_members(const ClassSpecifier& spec) {
        auto& w=wide_owner_;
        const auto& rows=spec.members;
        if(!slot_public(rows[1])||!slot_public(rows[21])||!rows[12]||rows[12]->kind!=DeclKind::Access||
           static_cast<const AccessDecl*>(rows[12])->access!=TokenKind::KW_PRIVATE)return false;
        const auto* b=w.pattern->scope->bindings;
        for(unsigned i=0;i<9;++i,b=b->next) {
            const auto* item=rows[i+2];
            if(!b||unit_alias(item,w.pattern)!=b||!step(item->location)||
               !wide_alias_target(static_cast<const AliasDecl&>(*item),b,i))return false;
            w.aliases[i]=b;
        }
        if(!wide_field(rows[11],b,nullptr,4))return false;
        b=b->next;
        const auto* m=w.pattern->members;
        for(unsigned i=0;i<4;++i,m=m->next,b=b->next) {
            if(!m||!b||!wide_field(rows[13+i],b,m,i))return false;
            w.fields[i]=b;
        }
        return wide_signatures(spec)&&wide_bodies();
    }
    // Check both the declarator and the actual resolved type. In
    // particular an overload cannot obtain a more permissive role by
    // replacing a borrowed pointer by the owning class, or vice versa.
    enum class WideType { None,Void,Bool,Unit,Size,Pointer,Read,Iter,CIter,Ref,CRef,Owner,Other,Move,View,Source };
    bool wide_view_name(const Name* n) {
        return n&&!n->global&&!n->dependent_qualifier&&!n->typename_keyword&&n->components.size==1&&
            invoke_component(n->last(),1)&&invoke_tag(views_.primary,views_.primary->owner,n->last())&&
            selector_written_type_arg(n->last().arguments[0],wide_owner_.unit->name);
    }
    bool wide_view_reference(const Type* type,const Name* n) {
        auto& w=wide_owner_;
        if(!wide_view_name(n)||!checked_type(type)||type->cv||type->kind!=TypeKind::Class)return false;
        const auto* c=ClassOf(type);
        const auto* f=c?c->templ:nullptr;
        if(w.view)return c==w.view;
        if(!f||f->pattern!=views_.primary||f->role!=TemplateRole::Specialization||!f->dependent||
           f->argument_count!=2||!f->arguments||!same_type(f->arguments[0],w.unit->type)||
           !same_type(f->arguments[1],views_.dependent->type)||f->dependent_repeats!=4||
           f->specialization_location!=n->last().location||f->definition_state!=FactState::NotStarted||
           f->explicit_instantiation||f->extern_instantiation||f->explicit_specialization||f->alias_stand_in||
           f->definition||f->definition_parameters||f->partial||f->head||c->scope||c->complete||
           c->layout!=FactState::NotStarted||c->owner!=views_.primary->owner||c->name!=views_.primary->name||
           c->key!=views_.primary->key)return false;
        w.view=c;
        return true;
    }
    bool wide_parameter(WideType role,const Type* type,const Slice<DeclSpecifier>& specs,
                        unsigned first,const Declarator* a,bool result,const TemplateParameterEntity* source) {
        using W=WideType;using K=TokenKind;
        const auto& w=wide_owner_;
        const bool cv=role==W::Read||role==W::CRef||role==W::Other||role==W::Source;
        const bool ptr=role==W::Pointer||role==W::Read||role==W::Source;
        const bool ref=role==W::Owner||role==W::Other||role==W::Move||role==W::Ref||role==W::CRef;
        if(!a||!checked_type(type)||type->cv||a->abstract||a->attributes||a->nested||a->c_nested_type_attributes||
           a->pack!=PackPosition::None||a->c_prototype_star||a->suffixes.size!=unsigned(result)||
           a->pointers.size!=unsigned(ptr||ref)||specs.size!=first+1+unsigned(cv)||
           (cv&&!search_word(specs[first],K::KW_CONST)))return false;
        const auto& s=specs[first+unsigned(cv)];
        if(ptr||ref) {
            const auto& p=a->pointers[0];
            if(p.kind!=(ptr?K::OP_STAR:role==W::Move?K::OP_LAND:K::OP_AMP)||p.atomic||p.alternative||
               p.class_name||!p.cv.empty()||type->kind!=(ptr?TypeKind::Pointer:role==W::Move?
               TypeKind::RValueReference:TypeKind::LValueReference)||!checked_type(type->element)||
               type->element->cv!=(cv?kConst:0))return false;
            type=type->element->unqualified;
        }
        switch(role) {
        case W::Void:return IsVoid(type)&&search_word(s,K::KW_VOID);
        case W::Bool:return pair_bool(type)&&search_word(s,K::KW_BOOL);
        case W::Size:return view_width(s,type);
        case W::Unit:case W::Read:case W::Pointer:case W::Ref:case W::CRef:
            return view_named(s,w.unit->name)&&same_type(type,w.unit->type);
        case W::Source:return source&&view_named(s,source->name)&&same_type(type,source->type);
        case W::Owner:case W::Move:case W::Other:
            return view_named(s,w.pattern->name)&&same_type(type,w.pattern->type);
        case W::Iter:case W::CIter:{
            const auto* b=w.aliases[role==W::Iter?5:6];
            return view_named(s,b->name)&&same_type(type,b->type);
        }
        case W::View:return s.kind==DeclSpecKind::Name&&wide_view_reference(type,s.name);
        default:return false;
        }
    }
    bool wide_method_head(const TemplateDecl& t,const FunctionEntity* f,unsigned i) {
        const auto* scope=f->template_parameters;
        const auto* h=HeadOf(f);
        const auto* pred=TemplateConstraint(t);
        const ConstraintPredicate* claim=nullptr;
        if(!scope||scope->parent!=wide_owner_.pattern->scope||scope->directives||!h||h->count!=1||
           h->trailing_pack!=1||!h->parameters||!h->parameters[0]||!h->parameters[0]->name||
           !t.parameters||t.parameters->parameters.size!=1||!t.parameters->parameters[0]||
           !NativeStrictTemplateAudit::constraint(analyzer_,f,claim)||!loan_predicate(f,claim,nullptr,pred)||
           bool(pred)!=(i==26)||h->parameters[0]->owner!=scope)return false;
        const auto* p=h->parameters[0];
        const auto* written=t.parameters->parameters[0];
        const auto* b=scope->bindings;
        if(!b||!b->next||b->next->entity!=f||b->next->next||b->entity!=p||b->name!=p->name||b->declared_in!=scope||b->introduced_by_using||
           b->hidden||b->invisible||!same_type(b->type,p->type)||p->name==wide_owner_.unit->name||
           p->index||p->depth!=1||p->pack||p->template_template||p->non_type||!p->canonical||
           !same_type(p->canonical->type,p->type)||written->name!=p->name||written->pack||
           written->kind!=TemplateParameterKind::Type||written->parameters||written->declarator||
           !written->specifiers.empty()||written->default_type||written->default_value||
           (h->defaults&&h->defaults[0])||(h->default_values&&h->default_values[0])||
           graph_.names.find(wide_owner_.pattern->scope,p->name)||
           (pred&&!exchange_trait(bare(pred),p->name,GnuTrait::IsIntegral)))return false;
        wide_owner_.methods[i].source=p->name;
        return true;
    }
    bool wide_signature(const Decl* item,unsigned i,WideType result,WideType first,WideType second) {
        using W=WideType;using K=TokenKind;
        auto& w=wide_owner_;
        const bool nested=i==20||i==26,peer=i>=58,ctor=i>=22&&i<=28;
        const bool special=ctor||i==29||i==33;
        const bool op=peer||(i>=30&&i<=32)||i==46||i==47;
        const bool cv=(i>=33&&i<=39)||(i>=41&&i<=47&&(i%2))||(i>=48&&i<=53);
        const bool nt=i==18||i==19||i==22||i==28||i==30||(i>=33&&i<=54&&i!=49&&i!=52)||peer;
        const auto* owner=w.pattern->scope;
        if(!item||!step(item->location)||(nested&&item->kind!=(i==20?DeclKind::Template:DeclKind::ConstrainedTemplate)))return false;
        const auto* td=nested?static_cast<const TemplateDecl*>(item):nullptr;
        if(td)item=td->declaration;
        if(!item||item->kind!=(special?DeclKind::SpecialMember:DeclKind::Function))return false;
        const auto* d=special?static_cast<const SpecialMemberDecl*>(item):nullptr;
        const auto* def=special?nullptr:static_cast<const FunctionDecl*>(item);
        const auto* b=special?d->declared:def->declared;
        const auto* a=special?d->declarator:def->declarator;
        const auto* attr=special?d->attributes:def->attributes;
        const auto& specs=special?d->specifiers:def->specifiers;
        const auto& body=special?d->body:def->body;
        const auto* f=function(b);
        const auto* t=f?f->type:nullptr;
        const unsigned argc=unsigned(first!=W::None)+unsigned(second!=W::None);
        if(!t||!a||!a->name||a->abstract||a->nested||a->attributes||a->pack!=PackPosition::None||
           a->c_nested_type_attributes||a->c_prototype_star||a->suffixes.size!=1||!binding_identity(b)||
           b->entity!=f||b->name!=f->name||!f->name||b->hidden||b->invisible!=peer||b->introduced_by_using||
           b->access!=(i<21?Access::Private:Access::Public)||!same_type(b->type,t)||!checked_type(t)||
           f->owner!=(peer?w.pattern->owner:owner)||b->declared_in!=f->owner||f->member==peer||
           f->is_static!=(i==17)||f->constructor!=ctor||f->destructor!=(i==29)||f->conversion!=(i==33)||
           f->is_operator!=op||f->nothrow!=nt||f->is_explicit||f->is_virtual||f->is_consteval||
           f->is_constexpr||f->noexcept_pending||f->noreturn!=(i==17)||f->naked||f->gnu_inline||f->always_inline||
           !f->defined||!f->is_inline||!f->inline_member||f->implicit||f->explicit_object||f->deleted||
           f->c_linkage||f->internal_linkage||f->contracts||f->defaulted!=(i==22)||f->templated!=nested||
           bool(f->templ)!=nested||f->instantiated||f->primary||f->explicit_instantiation||f->extern_instantiation||
           f->explicit_specialization||f->used||f->definition_demanded||f->demand_node||f->demands||f->last_demand||
           f->odr_use_observations||f->instantiation!=FactState::NotStarted||f->unanalyzed_body||
           graph_.symbol_attributes(f)||graph_.asm_label(f)||graph_.throw_specification(f)||
           graph_.object_alias_index.find(f)!=PointerMap::kMissing||f->unavailable||f->overloadable||
           f->builtin!=BuiltinFunction::None||f->allocation!=AllocationRole::None||
           t->kind!=TypeKind::Function||t->cv||t->variadic||t->param_count!=argc||(argc&&!t->params)||
           t->function_cv!=(cv?kConst:0)||!f->parameters||f->parameters->parameters.size!=argc||
           f->parameters->ellipsis||f->parameters->c_prototype_star||f->parameters->has_defaults!=(i==56)||
           f->default_arguments||!checked_type(t->element)||t->element->cv)return false;
        const auto& sig=a->suffixes[0];
        const auto& q=sig.qualifiers;
        if(sig.kind!=DeclaratorSuffixKind::Function||sig.parameters!=f->parameters||RequiresClause(&sig)||
           q.size!=unsigned(cv)+nt||(cv&&(q[0].kind!=FunctionQualifierKind::Cv||q[0].token!=K::KW_CONST))||
           (nt&&(q[cv].kind!=FunctionQualifierKind::Noexcept||q[cv].has_operand||q[cv].noexcept_operand))||
           a->name->qualified()||a->name->components.size!=1||a->name->typename_keyword||
           bool(attr)!=(i==17)||(attr&&(attr->kind!=AttributeKind::NoReturn||!attr->standard||attr->gnu||
            attr->on_type||attr->on_class||attr->next||attr->pack||attr->expression))||
           bool(body.ctor_initializer)!=(i==24||i==27)||body.try_block||body.reserved_call||
           (td&&!wide_method_head(*td,f,i)))return false;
        const auto& name=a->name->last();
        if(special) {
            if(d->name!=a->name||!specs.empty()||!a->pointers.empty()||bool(d->initializer)!=(i==22)||
               d->definition!=(i!=22)||name.has_arguments||name.template_keyword)return false;
            if(ctor&&!expected_param_name(d->name,w.pattern->name))return false;
            if(i==29&&(name.kind!=NameComponentKind::Destructor||name.destructor_decltype||
                       name.identifier!=w.pattern->name))return false;
            if(i==33) {
                if(name.kind!=NameComponentKind::Conversion||
                   !wide_view_reference(t->element,invocation_name(name.conversion)))return false;
            }else if(!IsVoid(t->element))return false;
        }else {
            if(op) {
                if(name.kind!=NameComponentKind::Operator||name.op!=f->operator_token||name.alternative||
                   name.template_keyword||name.has_arguments||name.op!=(peer?K::OP_EQ:i<33?K::OP_ASS:K::OP_LSQUARE))
                    return false;
            }else if(!expected_param_name(a->name,f->name))return false;
            const unsigned start=unsigned(peer||i==17);
            if((start&&(specs.empty()||!search_word(specs[0],peer?K::KW_FRIEND:K::KW_STATIC)))||
               !wide_parameter(result,t->element,specs,start,a,true,nullptr))return false;
        }
        w.methods[i].fn=f;
        if(i==22)return d->initializer->kind==InitializerKind::Default&&!d->initializer->expression&&
            d->initializer->arguments.empty()&&!body.body&&!f->scope&&!f->body;
        if(!f->scope||f->scope->entity!=f||f->scope->kind!=ScopeKind::Function||f->scope->directives||
           f->scope->parent!=(nested?f->template_parameters:owner)||!body.body||f->body!=&body||
           !f->definition_ordinal||f->definition_location!=item->location+1)return false;
        auto* arg=f->scope->bindings;
        for(unsigned j=0;j<argc;++j,arg=arg->next) {
            const auto* x=f->parameters->parameters[j];
            if(!arg||!arg->name||!x||x->explicit_object||!x->declarator||
               !expected_param_name(x->declarator->name,arg->name)||!exchange_parameter(f->scope,arg,arg->name,t->params[j])||
               !wide_parameter(j?second:first,t->params[j],x->specifiers,0,x->declarator,false,
                               nested?HeadOf(f)->parameters[0]:nullptr)||arg->name==w.unit->name||
               arg->name==w.methods[i].source||graph_.names.find(owner,arg->name)||
               bool(x->default_argument)!=(i==56&&j==1))return false;
            if(x->default_argument&&(x->default_argument->kind!=InitializerKind::Assign||
               !wide_zero(x->default_argument->expression)))return false;
            (j?w.methods[i].b:w.methods[i].a)=arg->name;
        }
        return !arg;
    }
    bool wide_view_overloads(const Identifier* id,uint32_t location) {
        if(!views_.pattern||!views_.pattern->scope)return false;
        const auto* entry=graph_.names.find(views_.pattern->scope,id);
        unsigned mask=0;
        for(const auto* node=entry?entry->functions:nullptr;node;node=node->next) {
            const auto* b=node->binding;
            const auto* f=function(b);
            if(!step(location)||!f||f->owner!=views_.pattern->scope||f->name!=id||b->access!=Access::Public||
               f->is_static||!f->is_constexpr||f->type->param_count!=1||f->type->function_cv!=kConst||
               view_type(f->type->element)!=VA::Bool)return false;
            const auto role=view_type(f->type->params[0]);
            const unsigned bit=role==VA::View?1:role==VA::Unit?2:role==VA::Pointer?4:0;
            if(!bit||(mask&bit)||(bit==1&&!f->nothrow))return false;
            mask|=bit;
        }
        return mask==7;
    }
    bool wide_signatures(const ClassSpecifier& spec) {
        using W=WideType;
        struct Signature {W result,first=W::None,second=W::None;};
        constexpr Signature sig[]={
            {W::Void},{W::Void},{W::Void,W::Owner},{W::Void,W::Source,W::Size},{W::None},
            {W::Void},{W::Void,W::Read,W::Size},{W::Void,W::Read},{W::Void,W::Size,W::Unit},
            {W::Void,W::Source,W::Source},{W::Void,W::Other},{W::Void,W::Move},{W::Void},
            {W::Owner,W::Move},{W::Owner,W::Other},{W::Owner,W::Read},{W::View},
            {W::Size},{W::Size},{W::Size},{W::Size},{W::Bool},{W::Read},{W::Pointer},{W::Read},
            {W::Iter},{W::CIter},{W::Iter},{W::CIter},{W::Ref,W::Size},{W::CRef,W::Size},
            {W::Bool,W::Unit},{W::Bool,W::Read},{W::Bool,W::View},
            {W::Bool,W::Unit},{W::Bool,W::Read},{W::Bool,W::View},
            {W::Void},{W::Void,W::Size},{W::Void,W::Size,W::Unit},{W::Void,W::Unit},
            {W::Bool,W::Other,W::Other},{W::Bool,W::Other,W::Read}
        };
        static_assert(sizeof(sig)/sizeof(*sig)==60-17);
        for(unsigned i=17;i<60;++i) {
            if(i==21)continue;
            const auto& s=sig[i-17];
            if(!wide_signature(spec.members[i],i,s.result,s.first,s.second))return false;
        }
        const auto& m=wide_owner_.methods;
        for(unsigned i:{40u,42u,44u,46u,48u,51u,58u})if(m[i].fn->name!=m[i+1].fn->name)return false;
        if(m[48].fn->name!=m[50].fn->name||m[51].fn->name!=m[53].fn->name||
           !wide_view_overloads(m[48].fn->name,m[48].fn->definition_location)||
           !wide_view_overloads(m[51].fn->name,m[51].fn->definition_location))return false;
        // Overloads within a role share a name. Reject any accidental
        // capture between otherwise unrelated roles.
        constexpr unsigned groups[]={17,18,19,20,34,35,36,37,38,39,40,42,44,48,51,54,55,56,57};
        for(unsigned a:groups)for(unsigned b:groups)if(a<b&&m[a].fn->name==m[b].fn->name)return false;
        return true;
    }
    bool wide_zero(const Expr* e) {
        if(!e||e->facts||e->kind!=ExprKind::FunctionalCast)return false;
        const auto& x=static_cast<const FunctionalCastExpr&>(*e);
        return x.type.size==1&&view_named(x.type[0],wide_owner_.unit->name)&&!x.compound_type&&!x.aggregate&&
            !x.compound_storage&&!x.compound_static&&!x.compound_static_copy&&x.arguments.empty()&&
            x.braced&&x.braced->elements.empty()&&!x.braced->facts;
    }
    // Only dependent, unevaluated bodies reach this matcher. Identify each
    // call by a checked declaration and each field by its own binding.
    static const Expr* wide_unary(const Expr* e,TokenKind op,bool post=false) {
        if(!e||e->facts||e->kind!=(post?ExprKind::Postfix:ExprKind::Unary))return nullptr;
        const auto& u=static_cast<const UnaryExpr&>(*e);
        return u.op==op&&!u.alternative?u.operand:nullptr;
    }
    static const Expr* wide_statement(const Stmt* item) {
        if(!item||item->kind!=StmtKind::Expression||item->selection_init)return nullptr;
        const auto& s=static_cast<const ExpressionStmt&>(*item);
        return !s.contract_assertion?s.expression:nullptr;
    }
    static const BinaryExpr* wide_set(const Stmt* item,bool ret=false) {
        const auto* e=ret?inert_return(item):wide_statement(item);
        return iterator_binary(e,TokenKind::OP_ASS,ExprKind::Assign);
    }
    static const ConditionalExpr* wide_choose(const Expr* e) {
        return e&&!e->facts&&e->kind==ExprKind::Conditional?static_cast<const ConditionalExpr*>(e):nullptr;
    }
    static const SubscriptExpr* wide_at(const Expr* e) {
        if(!e||e->facts||e->kind!=ExprKind::Subscript)return nullptr;
        const auto* s=static_cast<const SubscriptExpr*>(e);
        return !s->extended_subscript&&s->multi_arguments.empty()?s:nullptr;
    }
    static const Expr* wide_member(const Expr* e,const Identifier* name) {
        if(!e||e->facts||e->kind!=ExprKind::Member)return nullptr;
        const auto& m=static_cast<const MemberExpr&>(*e);
        return m.op==TokenKind::OP_DOT&&expected_param_name(m.member,name)?m.base:nullptr;
    }
    static const FunctionalCastExpr* wide_construct(const Expr* e,unsigned argc) {
        if(!e||e->facts||e->kind!=ExprKind::FunctionalCast)return nullptr;
        const auto* p=static_cast<const FunctionalCastExpr*>(e);
        return p->type.size==1&&p->type[0].kind==DeclSpecKind::Name&&p->arguments.size==argc&&
            !p->compound_type&&!p->compound_static&&!p->compound_static_copy&&!p->compound_storage&&
            !p->aggregate&&!p->braced?p:nullptr;
    }
    static const Expr* wide_cast(const Expr* e,const Identifier* name) {
        if(!e||e->facts||e->kind!=ExprKind::Cast)return nullptr;
        const auto& x=static_cast<const CastExpr&>(*e);
        return x.cast==TokenKind::KW_STATIC_CAST&&expected_param_name(invocation_name(x.type),name)?x.operand:nullptr;
    }
    const CallExpr* wide_call(const Expr* e,unsigned method,unsigned argc,const Identifier* object=nullptr) {
        const auto* fn=wide_owner_.methods[method].fn;
        const auto* x=writer_call(e,argc,nullptr);
        if(!fn||!x)return nullptr;
        if(object)return iterator_id(wide_member(x->callee,fn->name),object)?x:nullptr;
        return iterator_id(x->callee,fn->name)?x:nullptr;
    }
    const CallExpr* wide_traits_call(const Expr* e,unsigned role,unsigned argc) {
        const auto* x=writer_call(e,argc,nullptr);
        const auto* n=x?expected_id(x->callee):nullptr;
        const auto* f=units_.methods[role];
        return f&&n&&!n->global&&!n->typename_keyword&&n->components.size==2&&
            invoke_component(n->components[0],0)&&n->components[0].identifier==wide_owner_.aliases[1]->name&&
            invoke_component(n->last(),0)&&n->last().identifier==f->name?x:nullptr;
    }
    const CallExpr* wide_allocator_call(const Expr* e,bool release) {
        const auto* target=release?alloc_.release:alloc_.allocate;
        const auto* x=writer_call(e,release?2:1,nullptr);
        const auto* ctor=x&&target?wide_construct(wide_member(x->callee,target->name),0):nullptr;
        return ctor&&view_named(ctor->type[0],wide_owner_.aliases[2]->name)?x:nullptr;
    }
    bool wide_clean_if(const IfStmt* s) {
        return s&&!s->else_branch&&!s->condition.declaration&&!s->is_constexpr&&
            s->consteval_kind==IfStmt::Consteval::None&&s->then_branch&&!s->then_branch->selection_init;
    }
    bool wide_throw(const Stmt* s) {
        if(!s||s->kind!=StmtKind::Throw)return false;
        const auto* x=wide_construct(static_cast<const ValueStmt*>(s)->value,1);
        const auto* id=x?x->type[0].name:nullptr;
        if(!plain_name(id)||id->qualified()||id->typename_keyword)return false;
        const auto* ns=wide_owner_.pattern->owner;
        const auto* e=graph_.names.find(ns,id->last().identifier);
        const auto* tag=e&&e->type==e->tag&&!e->value?e->tag:nullptr;
        const auto* c=tag&&tag->entity&&tag->entity->kind==EntityKind::Class?
            static_cast<const ClassEntity*>(tag->entity):nullptr;
        if(!c||!interfaces_.contains(c)||c->owner!=ns||tag->introduced_by_using||
           !c->scope||!c->bases||c->bases->is_virtual||c->bases->next||c->bases->access!=Access::Public||
           !c->bases->base||c->bases->base->kind!=EntityKind::Class||c->members||
           !static_cast<const ClassEntity*>(c->bases->base)->members||
           graph_.names.find(wide_owner_.pattern->scope,c->name))return false;
        std::string label;
        return writer_literal(x->arguments[0],label,false);
    }
    bool wide_release(const Stmt* item) {
        const auto* branch=search_if(item);
        const auto* ptr=wide_owner_.fields[0]->name;
        if(!wide_clean_if(branch)||!iterator_id(branch->condition.expression,ptr))return false;
        const auto* call=wide_allocator_call(wide_statement(branch->then_branch),true);
        const auto* n=call?iterator_binary(call->arguments[1],TokenKind::OP_PLUS):nullptr;
        return n&&iterator_id(call->arguments[0],ptr)&&iterator_id(n->left,wide_owner_.fields[2]->name)&&
            iterator_literal(n->right,"1");
    }
    bool wide_take(const CompoundItems& body,const Identifier* other) {
        for(unsigned i=0;i<6;++i) {
            const auto* field=wide_owner_.fields[i%3]->name;
            const auto* set=wide_set(body[i]);
            if(!set||!iterator_id(wide_member(i<3?set->right:set->left,field),other))return false;
            if(i<3) {
                if(!iterator_id(set->left,field))return false;
            }else if(i==3?!view_keyword(set->right,TokenKind::KW_NULLPTR):!iterator_literal(set->right,"0"))return false;
        }
        return true;
    }
    bool wide_construct_body(unsigned i,const CompoundItems& body) {
        using K=TokenKind;
        const auto& row=wide_owner_.methods[i];
        const auto* a=row.a;
        if(i==24||i==27) {
            const auto* init=row.fn->body->ctor_initializer;
            if(!init||init->initializers.size!=1||body.size)return false;
            const auto& target=init->initializers[0];
            if(target.pack||target.braced||target.list||target.arguments.size!=2||
               !expected_param_name(target.name,wide_owner_.pattern->name))return false;
            const auto* x=target.arguments[0];
            const auto* y=target.arguments[1];
            if(i==27)return wide_call(x,41,0,a)&&wide_call(y,34,0,a);
            const auto* length=wide_traits_call(y,2,1);
            return length&&iterator_id(x,a)&&iterator_id(length->arguments[0],a);
        }
        if(body.size!=1)return false;
        const auto* e=wide_statement(body[0]);
        if(i==29)return wide_call(e,18,0);
        const auto* call=wide_call(e,i==28?19:i==25?56:20,i==28?1:2);
        if(!call||!iterator_id(call->arguments[0],a))return false;
        if(i==28)return true;
        const auto* rhs=call->arguments[1];
        if(i!=26)return iterator_id(rhs,row.b);
        const auto* choice=wide_choose(rhs);
        const auto* cond=choice?iterator_binary(choice->condition,K::OP_EQ):nullptr;
        const auto* diff=choice?iterator_binary(wide_cast(choice->else_expr,views_.width_name),K::OP_MINUS):nullptr;
        return cond&&diff&&iterator_id(cond->left,a)&&iterator_id(cond->right,row.b)&&iterator_literal(choice->then_expr,"0")&&
            iterator_id(diff->left,row.b)&&iterator_id(diff->right,a);
    }
    static bool wide_self(const Expr* e) {
        return view_keyword(wide_unary(e,TokenKind::OP_STAR),TokenKind::KW_THIS);
    }
    bool wide_assign(unsigned i,const CompoundItems& body) {
        using K=TokenKind;
        const auto* arg=wide_owner_.methods[i].a;
        const auto* stmt=body[0];
        if(i!=32) {
            const auto* branch=search_if(stmt);
            if(!wide_clean_if(branch)||!wide_self(inert_return(body[1])))return false;
            const auto* guard=iterator_binary(branch->condition.expression,K::OP_NE);
            if(!guard||!view_keyword(guard->left,K::KW_THIS)||!iterator_id(wide_unary(guard->right,K::OP_AMP),arg))
                return false;
            stmt=branch->then_branch;
        }
        if(i==30) {
            if(stmt->kind!=StmtKind::Compound)return false;
            const auto& seq=static_cast<const CompoundStmt*>(stmt)->items;
            if(seq.size!=2||!wide_call(wide_statement(seq[0]),18,0))return false;
            const auto* take=wide_call(wide_statement(seq[1]),19,1);
            return take&&iterator_id(take->arguments[0],arg);
        }
        const auto* set=wide_set(stmt,i==32);
        const auto* ctor=set?wide_construct(set->right,1):nullptr;
        return ctor&&wide_self(set->left)&&view_named(ctor->type[0],wide_owner_.pattern->name)&&
            iterator_id(ctor->arguments[0],arg);
    }
    bool wide_read(unsigned i,const Expr* e) {
        using K=TokenKind;
        const auto& w=wide_owner_;
        const auto* size=w.fields[1]->name;
        if(!e||e->facts)return false;
        if(i==33) {
            if(e->kind!=ExprKind::BracedInit)return false;
            const auto& items=static_cast<const BracedInitList*>(e)->elements;
            return items.size==2&&wide_call(items[0],41,0)&&iterator_id(items[1],size);
        }
        if(i<=36)return iterator_id(e,i==36?w.fields[2]->name:size);
        if(i==37) {
            const auto* sub=iterator_binary(e,K::OP_MINUS);
            const auto* div=sub?iterator_binary(sub->left,K::OP_DIV):nullptr;
            if(!div||!iterator_literal(sub->right,"1")||
               !iterator_literal(wide_cast(div->left,views_.width_name),"9223372036854775807L")||
               !div->right||div->right->facts||div->right->kind!=ExprKind::Sizeof)return false;
            const auto& extent=static_cast<const SizeofExpr&>(*div->right);
            return !extent.operand&&expected_param_name(invocation_name(extent.type),w.unit->name);
        }
        if(i==38) {
            const auto* eq=iterator_binary(e,K::OP_EQ);
            return eq&&iterator_id(eq->left,size)&&iterator_literal(eq->right,"0");
        }
        if(i==40||i==41) {
            const auto* choice=wide_choose(e);
            const auto* ptr=w.fields[0]->name;
            return choice&&iterator_id(choice->condition,ptr)&&iterator_id(choice->then_expr,ptr)&&
                iterator_id(wide_unary(choice->else_expr,K::OP_AMP),w.fields[3]->name);
        }
        const unsigned method=i%2?41:40;
        if(i==44||i==45) {
            const auto* sum=iterator_binary(e,K::OP_PLUS);
            return sum&&wide_call(sum->left,method,0)&&iterator_id(sum->right,size);
        }
        if(i==46||i==47) {
            const auto* at=wide_at(e);
            return at&&wide_call(at->base,method,0)&&iterator_id(at->index,w.methods[i].a);
        }
        return wide_call(e,method,0);
    }
    // Locals are owned by the existing lexical block. Do not instantiate
    // the dependent 'auto' result of the policy length query.
    const Identifier* wide_local(unsigned i,const Decl* d,unsigned role,const Expr*& init) {
        using K=TokenKind;
        if(!d||d->kind!=DeclKind::Simple||!step(d->location))return nullptr;
        const auto& s=static_cast<const SimpleDecl&>(*d);
        const auto& row=wide_owner_.methods[i];
        if(s.decomposition||s.attributes||s.declarators.size!=1||s.specifiers.size!=(role==2?2u:1u))return nullptr;
        const auto& x=s.declarators[0];
        const auto* b=x.declared;
        const auto* v=b&&b->entity&&b->entity->kind==EntityKind::Variable?static_cast<const VariableEntity*>(b->entity):nullptr;
        const auto* a=x.declarator;
        if(!v||!v->name||!v->owner||v->owner->kind!=ScopeKind::Block||!enclosing_scope(row.fn->scope,v->owner)||
           v->is_static||v->is_thread_local||v->is_extern||v->is_constexpr||v->member||v->constructor||v->alignment_request||
           v->structured_binding||v->c_scope_cleanup||b->kind!=BindingKind::Variable||b->declared_in!=v->owner||
           b->name!=v->name||b->hidden||b->invisible||b->introduced_by_using||
           !a||!expected_param_name(a->name,v->name)||!x.initializer||!x.initializer->arguments.empty()||
           x.initializer->kind!=InitializerKind::Assign||!x.initializer->expression||x.initializer->expression->facts||
           v->name==row.a||v->name==row.b||v->name==row.source||v->name==wide_owner_.unit->name||
           v->name==views_.width_name||graph_.names.find(wide_owner_.pattern->scope,v->name))return nullptr;
        const auto* slot=graph_.names.find(v->owner,v->name);
        if(!slot||slot->value!=b||slot->type||slot->functions)return nullptr;
        init=x.initializer->expression;
        if(role==2)return search_scalar_declarator(a)&&search_word(s.specifiers[0],K::KW_CONST)&&
            search_word(s.specifiers[1],K::KW_AUTO)?v->name:nullptr;
        if(!same_type(b->type,v->type))return nullptr;
        if(role==1)return cast_reference_declarator(a,K::OP_STAR,false,false)&&
            view_named(s.specifiers[0],wide_owner_.unit->name)&&
            same_type(v->type,wide_owner_.aliases[5]->type)?v->name:nullptr;
        return search_scalar_declarator(a)&&view_width(s.specifiers[0],v->type)&&iterator_literal(init,"0")?v->name:nullptr;
    }
    bool wide_loop(unsigned i,const Stmt* item,const Identifier* next) {
        using K=TokenKind;
        if(!item||item->kind!=StmtKind::For||item->selection_init)return false;
        const auto& loop=static_cast<const ForStmt&>(*item);
        const auto& w=wide_owner_;
        const auto& m=w.methods[i];
        const Expr* init=nullptr;
        const auto* index=wide_local(i,loop.init_declaration,0,init);
        if(!index||index==next||loop.init_expression||!loop.condition||loop.condition->declaration||
           !iterator_id(wide_unary(loop.iteration,K::OP_INC),index))return false;
        const auto* test=iterator_binary(loop.condition->expression,next?K::OP_LE:K::OP_LT);
        const auto* set=wide_set(loop.body);
        if(!test||!iterator_id(test->left,index)||!iterator_id(test->right,next?w.fields[1]->name:m.b)||
           !set||!unit_read(set->left,next?next:w.fields[0]->name,index))return false;
        if(!next)return unit_read(wide_cast(set->right,w.unit->name),m.a,index);
        const auto* at=wide_at(set->right);
        return at&&iterator_id(at->index,index)&&wide_call(at->base,40,0);
    }
    bool wide_early(const IfStmt* s) {
        return wide_clean_if(s)&&s->then_branch->kind==StmtKind::Return&&
            !static_cast<const ValueStmt*>(s->then_branch)->value;
    }
    bool wide_initialize(const CompoundItems& body) {
        const auto* count=wide_owner_.methods[20].b;
        const auto* guard=search_if(body[0]);
        const auto* call=wide_call(wide_statement(body[1]),55,1);
        const auto* end=wide_set(body[3]);
        const auto* size=wide_set(body[4]);
        return wide_early(guard)&&iterator_id(wide_unary(guard->condition.expression,TokenKind::OP_LNOT),count)&&
            call&&iterator_id(call->arguments[0],count)&&wide_loop(20,body[2],nullptr)&&
            end&&unit_read(end->left,wide_owner_.fields[0]->name,count)&&wide_zero(end->right)&&
            size&&iterator_id(size->left,wide_owner_.fields[1]->name)&&iterator_id(size->right,count);
    }
    bool wide_reserve(const CompoundItems& body) {
        using K=TokenKind;
        const auto& w=wide_owner_;
        const auto* count=w.methods[55].a;
        const auto* cap=w.fields[2]->name;
        const auto* early=search_if(body[0]);
        const auto* fail=search_if(body[1]);
        if(!wide_early(early)||!wide_clean_if(fail)||!wide_call(wide_statement(fail->then_branch),17,0))return false;
        const auto* first=iterator_binary(early->condition.expression,K::OP_LE);
        const auto* second=iterator_binary(fail->condition.expression,K::OP_GT);
        const Expr* init=nullptr;
        const auto* next=wide_local(55,iterator_declaration(body[2],DeclKind::Simple),1,init);
        const auto* call=wide_allocator_call(init,false);
        const auto* length=call?iterator_binary(call->arguments[0],K::OP_PLUS):nullptr;
        const auto* change=wide_set(body[5]);
        const auto* commit=wide_set(body[6]);
        return first&&iterator_id(first->left,count)&&iterator_id(first->right,cap)&&
            second&&iterator_id(second->left,count)&&wide_call(second->right,37,0)&&next&&
            length&&iterator_id(length->left,count)&&iterator_literal(length->right,"1")&&
            wide_loop(55,body[3],next)&&wide_call(wide_statement(body[4]),18,0)&&
            change&&iterator_id(change->left,w.fields[0]->name)&&iterator_id(change->right,next)&&
            commit&&iterator_id(commit->left,cap)&&iterator_id(commit->right,count);
    }
    bool wide_set_size(unsigned i,const CompoundItems& body) {
        using K=TokenKind;
        const auto& w=wide_owner_;
        const auto* count=w.methods[i].a;
        const auto* size=w.fields[1]->name;
        const auto* set=wide_set(body[count?2:0]);
        const auto* end=wide_set(body[count?3:1]);
        const auto* at=end?wide_at(end->left):nullptr;
        if(!set||!iterator_id(set->left,size)||!at||!wide_call(at->base,40,0)||!wide_zero(end->right))return false;
        if(!count)return iterator_literal(set->right,"0")&&iterator_literal(at->index,"0");
        const auto* reserve=wide_call(wide_statement(body[0]),55,1);
        if(!reserve||!iterator_id(reserve->arguments[0],count)||!iterator_id(set->right,count)||
           !iterator_id(at->index,count)||!body[1]||body[1]->kind!=StmtKind::While)return false;
        const auto& loop=static_cast<const ConditionalLoopStmt&>(*body[1]);
        const auto* cond=iterator_binary(loop.condition.expression,K::OP_LT);
        const auto* put=wide_set(loop.body);
        const auto* lhs=put?wide_at(put->left):nullptr;
        return !loop.condition.declaration&&cond&&iterator_id(cond->left,size)&&iterator_id(cond->right,count)&&
            lhs&&iterator_id(lhs->base,w.fields[0]->name)&&iterator_id(wide_unary(lhs->index,K::OP_INC,true),size)&&
            iterator_id(put->right,w.methods[i].b);
    }
    bool wide_append(const CompoundItems& body) {
        using K=TokenKind;
        const auto& w=wide_owner_;
        const auto* count=w.fields[1]->name;
        const auto* ptr=w.fields[0]->name;
        const auto* full=search_if(body[0]);
        if(!wide_clean_if(full)||full->then_branch->kind!=StmtKind::Compound)return false;
        const auto* cond=iterator_binary(full->condition.expression,K::OP_EQ);
        const auto& grow=static_cast<const CompoundStmt*>(full->then_branch)->items;
        if(!cond||!iterator_id(cond->left,count)||!iterator_id(cond->right,w.fields[2]->name)||grow.size!=2)return false;
        const auto* fail=search_if(grow[0]);
        if(!wide_clean_if(fail)||!wide_call(wide_statement(fail->then_branch),17,0))return false;
        const auto* at_limit=iterator_binary(fail->condition.expression,K::OP_EQ);
        const auto* reserve=wide_call(wide_statement(grow[1]),55,1);
        const auto* choose=reserve?wide_choose(reserve->arguments[0]):nullptr;
        const auto* test=choose?iterator_binary(choose->condition,K::OP_GT):nullptr;
        const auto* half=test?iterator_binary(test->right,K::OP_DIV):nullptr;
        const auto* nonempty=choose?wide_choose(choose->else_expr):nullptr;
        const auto* twice=nonempty?iterator_binary(nonempty->then_expr,K::OP_STAR):nullptr;
        if(!at_limit||!iterator_id(at_limit->left,count)||!wide_call(at_limit->right,37,0)||
           !half||!wide_call(half->left,37,0)||!iterator_literal(half->right,"2")||!iterator_id(test->left,count)||
           !wide_call(choose->then_expr,37,0)||!twice||!iterator_id(nonempty->condition,count)||
           !iterator_literal(nonempty->else_expr,"1")||!iterator_literal(twice->left,"2")||!iterator_id(twice->right,count))
            return false;
        const auto* put=wide_set(body[1]);
        const auto* lhs=put?wide_at(put->left):nullptr;
        const auto* end=wide_set(body[2]);
        return lhs&&iterator_id(lhs->base,ptr)&&iterator_id(wide_unary(lhs->index,K::OP_INC,true),count)&&
            iterator_id(put->right,w.methods[57].a)&&end&&unit_read(end->left,ptr,count)&&wide_zero(end->right);
    }
    bool wide_search(unsigned i,const CompoundItems& body) {
        using K=TokenKind;
        const auto& w=wide_owner_;
        const auto* arg=w.methods[i].a;
        const auto* count=w.fields[1]->name;
        const auto* value=inert_return(body[body.size-1]);
        const bool prefix=i<51;
        if(i==50||i==53) {
            const auto* call=writer_call(value,1,nullptr);
            const auto* ctor=call?wide_construct(wide_member(call->callee,w.methods[i].fn->name),2):nullptr;
            return ctor&&wide_view_name(ctor->type[0].name)&&wide_call(ctor->arguments[0],41,0)&&
                iterator_id(ctor->arguments[1],count)&&iterator_id(call->arguments[0],arg);
        }
        const auto* both=iterator_binary(value,K::OP_LAND);
        if(!both)return false;
        if(i==48||i==51) {
            const auto* call=wide_traits_call(both->right,0,2);
            const auto* at=call?wide_at(call->arguments[0]):nullptr;
            if(!at||!iterator_id(both->left,count)||!wide_call(at->base,41,0)||!iterator_id(call->arguments[1],arg))return false;
            if(prefix)return iterator_literal(at->index,"0");
            const auto* sub=iterator_binary(at->index,K::OP_MINUS);
            return sub&&iterator_id(sub->left,count)&&iterator_literal(sub->right,"1");
        }
        const Expr* init=nullptr;
        const auto* n=wide_local(i,iterator_declaration(body[0],DeclKind::Simple),2,init);
        const auto* length=wide_traits_call(init,2,1);
        const auto* bound=iterator_binary(both->left,K::OP_LE);
        const auto* cmp=wide_traits_call(wide_unary(both->right,K::OP_LNOT),4,3);
        if(!n||!length||!iterator_id(length->arguments[0],arg)||!bound||!iterator_id(bound->left,n)||
           !iterator_id(bound->right,count)||!cmp||!iterator_id(cmp->arguments[1],arg)||!iterator_id(cmp->arguments[2],n))
            return false;
        if(prefix)return wide_call(cmp->arguments[0],41,0);
        const auto* sub=iterator_binary(cmp->arguments[0],K::OP_MINUS);
        const auto* end=sub?iterator_binary(sub->left,K::OP_PLUS):nullptr;
        return end&&iterator_id(sub->right,n)&&iterator_id(end->right,count)&&wide_call(end->left,41,0);
    }
    bool wide_equal(unsigned i,const Expr* expr) {
        using K=TokenKind;
        const auto& m=wide_owner_.methods[i];
        const auto* both=iterator_binary(expr,K::OP_LAND);
        const auto* eq=both?iterator_binary(both->left,K::OP_EQ):nullptr;
        const auto* cmp=both?wide_traits_call(wide_unary(both->right,K::OP_LNOT),4,3):nullptr;
        if(!eq||!cmp||!wide_call(eq->left,34,0,m.a)||!wide_call(cmp->arguments[0],41,0,m.a)||
           !wide_call(cmp->arguments[2],34,0,m.a))return false;
        if(i==58)return wide_call(eq->right,34,0,m.b)&&wide_call(cmp->arguments[1],41,0,m.b);
        const auto* length=wide_traits_call(eq->right,2,1);
        return length&&iterator_id(length->arguments[0],m.b)&&iterator_id(cmp->arguments[1],m.b);
    }
    bool wide_body(unsigned i,const CompoundItems& body) {
        const auto& m=wide_owner_.methods[i];
        if(i>=23&&i<=29)return wide_construct_body(i,body);
        const unsigned count=i==19?6:i==20?5:i==55?7:i==56?4:i==57?3:
            (i==30||i==31||i==49||i==52||i==54)?2:1;
        if(body.size!=count)return false;
        for(const auto* s:body)if(!s||s->selection_init||
            (s->kind==StmtKind::Expression&&static_cast<const ExpressionStmt*>(s)->contract_assertion))return false;
        if(i==17)return wide_throw(body[0]);
        if(i==18)return wide_release(body[0]);
        if(i==19)return wide_take(body,m.a);
        if(i==20)return wide_initialize(body);
        if(i<=32)return wide_assign(i,body);
        if(i<=47)return wide_read(i,inert_return(body[0]));
        if(i<=53)return wide_search(i,body);
        if(i==54||i==56)return wide_set_size(i,body);
        if(i==55)return wide_reserve(body);
        if(i==57)return wide_append(body);
        return wide_equal(i,inert_return(body[0]));
    }
    bool wide_bodies() {
        for(unsigned i=17;i<60;++i) {
            if(i==21||i==22)continue;
            const auto* f=wide_owner_.methods[i].fn;
            if(!step(f->definition_location)||!wide_body(i,f->body->body->items))return false;
        }
        return true;
    }
    bool wide_string_template(const TemplateDecl& t,const Scope* home) {
        using K=TokenKind;
        auto& row=wide_owner_;
        const auto* family=text_owner_.primary;
        if(!family||!text_owner_.narrow||row.pattern||!views_.dependent||!text_owner_.dependent_allocator||
           !units_.policy||!alloc_.type||family->owner!=home||!t.parameters||t.parameters->parameters.size!=1||
           t.kind!=DeclKind::Template||TemplateConstraint(t)||!t.declaration||t.declaration->kind!=DeclKind::Class)
            return false;
        const auto& x=static_cast<const ClassDecl&>(*t.declaration).specifier;
        const auto* w=x.kind==DeclSpecKind::Class?x.class_specifier:nullptr;
        if(!w||!w->name||w->name->components.size!=1||w->name->global||w->name->typename_keyword||
           w->name->dependent_qualifier||!invoke_component(w->name->last(),3)||
           !invoke_tag(family,home,w->name->last())||!step(t.location))return false;
        const auto* c=selector_definition(w,t.location);
        const auto* f=c?c->templ:nullptr;
        if(!f||!family->templ||family->templ->partial_positions!=2||family->templ->partials||
           w->key!=K::KW_CLASS||w->storage||w->has_base_clause||w->attributes||w->pack||
           w->final||!w->bases.empty()||w->members.size!=60||f->pattern!=family||
           f->role!=TemplateRole::Partial||f->definition!=w||f->partials||f->next_partial||f->partial||
           f->alias_stand_in||f->explicit_specialization||f->explicit_instantiation||f->extern_instantiation||
           !f->dependent||f->argument_count!=3||!f->arguments||!f->definition_ordinal||
           !probe_head(t,f->head,f->definition_parameters,home)||c->owner!=home||c->key!=w->key||
           c->name!=family->name||!c->scope||c->scope->entity!=c||c->scope->directives||
           c->scope->parent!=f->definition_parameters||!c->complete||c->empty||c->anonymous||
           c->dynamic||c->polymorphic||c->alignment_request||c->pack||c->packed||c->inherits_constructors||
           c->may_alias||c->layout!=FactState::NotStarted||!c->members||c->member_count!=4||
           !c->members_initialized||!c->user_declared_constructor||!c->has_conversion_functions||
           c->bases||c->base_count||c->dependent_bases||!checked_type(c->type)||c->type->cv||
           c->type->kind!=TypeKind::Class||c->type->entity!=c||!isolated_at(home,f->definition_ordinal))return false;
        const auto* p=f->head->parameters[0];
        const auto& args=w->name->last().arguments;
        if(!p->name||!selector_written_type_arg(args[0],p->name)||!same_type(f->arguments[0],p->type))return false;
        for(unsigned i=1;i<=2;++i) {
            const auto* cls=i==1?units_.policy:alloc_.type;
            const auto* n=invocation_name(args[i].type);
            const auto* form=i==1?views_.dependent:text_owner_.dependent_allocator;
            if(args[i].pack||args[i].expression||!n||n->components.size!=1||n->global||n->typename_keyword||
               n->dependent_qualifier||!invoke_component(n->last(),1)||!invoke_tag(cls,home,n->last())||
               !selector_written_type_arg(n->last().arguments[0],p->name)||p->name==cls->name||
               !same_type(f->arguments[i],form->type)||!form->templ||form->templ->pattern!=cls||
               !form->templ->arguments||!same_type(form->templ->arguments[0],p->type))return false;
        }
        row.pattern=c;
        row.unit=p;
        if(!wide_string_guard(w->members[0])||!wide_string_members(*w))return false;
        row.checked=true;
        ++out_.lookup_identity_checks;
        return true;
    }
