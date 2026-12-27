// Exact actual declaration-only expected alternative constraints.
// This is NOT expected storage, an object/union lifetime or copy ABI proof.
    struct ExpectedAlternativePattern {
        const ClassEntity* ref_predicate;
        const ClassEntity* same_predicate;
        const ClassEntity* cv_transform;
        const FunctionEntity* declval;
        const VariableEntity* valid;
        const ClassSpecifier* written;
    };
    std::unordered_map<const ClassEntity*,ExpectedAlternativePattern> expected_alternative_patterns_;
    static const BinaryExpr* expected_binary(const Expr* e,TokenKind op,ExprKind kind=ExprKind::Binary) {
        e=bare(e);
        return e&&e->kind==kind&&static_cast<const BinaryExpr*>(e)->op==op?
            static_cast<const BinaryExpr*>(e):nullptr;
    }
    static const Name* expected_id(const Expr* e) {
        e=bare(e);return e&&e->kind==ExprKind::Id?static_cast<const IdExpr*>(e)->name:nullptr;
    }
    static bool expected_literal(const Expr* e,std::string_view token) {
        e=bare(e);if(!e||e->kind!=ExprKind::Literal)return false;
        const auto& l=static_cast<const LiteralExpr&>(*e);
        return !l.floating&&!l.imaginary&&!l.has_string_value&&l.spelling.text&&
            std::string_view(l.spelling.text,l.spelling.length)==token;
    }
    static bool expected_true(const Expr* e) {
        e=bare(e);return e&&e->kind==ExprKind::KeywordLiteral&&
            static_cast<const KeywordLiteralExpr*>(e)->keyword==TokenKind::KW_TRUE;
    }
    static bool expected_param_name(const Name* n,const Identifier* id) {
        return plain_name(n)&&!n->global&&n->components.size==1&&n->last().identifier==id;
    }
    const ClassEntity* expected_predicate(const Name* n,const Scope* scope,uint32_t count,const Identifier* t) {
        if(!n||n->global||n->components.size!=2||n->typename_keyword)return nullptr;
        const auto& first=n->components[0];const auto& last=n->components[1];
        if(first.kind!=NameComponentKind::Identifier||first.template_keyword||!first.has_arguments||
           first.arguments.size!=count||!selector_written_type_arg(first.arguments[0],t)||
           last.kind!=NameComponentKind::Identifier||last.template_keyword||last.has_arguments)return nullptr;
        const auto* entry=graph_.names.find(scope,first.identifier);const auto* tag=entry?entry->tag:nullptr;
        const auto* cls=tag&&IsClassTemplate(tag)&&tag->entity&&tag->entity->kind==EntityKind::Class?
            static_cast<const ClassEntity*>(tag->entity):nullptr;
        return cls&&cls->owner==scope&&tag->declared_in==scope?cls:nullptr;
    }
    bool expected_written_ref(const TypeId* t,const Identifier* id,bool cv) {
        if(!t||t->specifiers.size!=(cv?2u:1u)||!t->declarator)return false;
        uint32_t names=0,quals=0;
        for(const auto& s:t->specifiers) {
            if(s.kind==DeclSpecKind::Name&&expected_param_name(s.name,id))++names;
            else if(s.kind==DeclSpecKind::Keyword&&s.keyword==TokenKind::KW_CONST)++quals;
            else return false;
        }
        const auto* d=t->declarator;
        if(names!=1||quals!=uint32_t(cv)||!d->abstract||d->name||d->nested||d->attributes||d->pack!=PackPosition::None||
           d->c_prototype_star||d->c_nested_type_attributes||!d->suffixes.empty()||d->pointers.size!=1)return false;
        const auto& ref=d->pointers[0];
        return ref.kind==TokenKind::OP_AMP&&!ref.class_name&&ref.cv.empty()&&!ref.atomic;
    }
    const FunctionEntity* expected_written_declval(const Expr* e,const Scope* rt,const Identifier* id,bool cv) {
        e=bare(e);if(!e||e->kind!=ExprKind::Call||!rt||!rt->entity||!rt->parent||!rt->parent->entity)return nullptr;
        const auto& c=static_cast<const CallExpr&>(*e);const auto* n=expected_id(c.callee);
        if(!c.arguments.empty()||!n||n->global||n->dependent_qualifier||n->components.size!=3)return nullptr;
        for(uint32_t i=0;i<2;++i)
            if(n->components[i].kind!=NameComponentKind::Identifier||n->components[i].has_arguments||n->components[i].template_keyword)return nullptr;
        if(n->components[0].identifier!=rt->parent->entity->name||n->components[1].identifier!=rt->entity->name)return nullptr;
        const auto& last=n->last();
        if(last.kind!=NameComponentKind::Identifier||last.template_keyword||!last.has_arguments||last.arguments.size!=1)return nullptr;
        const auto& a=last.arguments[0];
        if(a.pack||a.expression||!expected_written_ref(a.type,id,cv))return nullptr;
        const auto* v=graph_.names.find(rt,last.identifier);const FunctionEntity* found=nullptr;
        for(const auto* f=v?v->functions:nullptr;f;f=f->next) {
            const auto* z=function(f->binding);
            if(!z||!template_patterns_.contains(z)||z->owner!=rt||z->defined||z->member||z->body||!z->nothrow||
               !z->type||z->type->kind!=TypeKind::Function||z->type->param_count||z->type->variadic)continue;
            const auto* h=HeadOf(z);const auto* result=z->type->element;
            if(!h||h->count!=1||!h->parameters||!result||result->kind!=TypeKind::RValueReference||
               !same_type(result->element,h->parameters[0]->type)||found)return nullptr;
            found=z;
        }
        return found;
    }
    static const TypeTraitExpr* expected_noexcept(const Expr* e) {
        e=bare(e);if(!e||e->kind!=ExprKind::TypeTrait)return nullptr;
        const auto& n=static_cast<const TypeTraitExpr&>(*e);
        return n.keyword==TokenKind::KW_NOEXCEPT&&!n.type&&n.operand?&n:nullptr;
    }
    bool expected_size_pattern(const Expr* e,const Identifier* id,bool alignment) {
        e=bare(e);const auto* b=expected_binary(e,TokenKind::OP_LE);
        if(!b||!expected_literal(b->right,alignment?"16":"64"))return false;
        const auto* l=bare(b->left);
        if(!l)return false;
        if(alignment) {
            if(l->kind!=ExprKind::TypeTrait)return false;
            const auto& t=static_cast<const TypeTraitExpr&>(*l);
            return t.keyword==TokenKind::KW_ALIGNOF&&!t.operand&&expected_param_name(transform_name(t.type),id);
        }
        if(l->kind!=ExprKind::Sizeof)return false;
        const auto& s=static_cast<const SizeofExpr&>(*l);
        return s.type?(!s.operand&&expected_param_name(transform_name(s.type),id)):
            s.parenthesized&&expected_param_name(expected_id(s.operand),id);
    }
    static const StaticAssertDecl* expected_assert(const ClassSpecifier* w,uint32_t n) {
        if(!w||w->members.size!=6||n>=5||!w->members[n]||w->members[n]->kind!=DeclKind::StaticAssert)return nullptr;
        const auto* a=static_cast<const StaticAssertDecl*>(w->members[n]);
        return a->condition&&!a->independent_condition&&!a->user_defined_message?a:nullptr;
    }
    const VariableEntity* expected_valid_member(const ClassSpecifier* w,const ClassEntity* owner) {
        if(!w||w->members.size!=6||!w->members[5]||w->members[5]->kind!=DeclKind::Simple)return nullptr;
        const auto& d=static_cast<const SimpleDecl&>(*w->members[5]);
        if(d.attributes||d.decomposition||d.declarators.size!=1||d.specifiers.size!=3)return nullptr;
        const TokenKind spec[]={TokenKind::KW_STATIC,TokenKind::KW_CONSTEXPR,TokenKind::KW_BOOL};
        for(uint32_t i=0;i<3;++i)if(d.specifiers[i].kind!=DeclSpecKind::Keyword||d.specifiers[i].keyword!=spec[i])return nullptr;
        const auto& x=d.declarators[0];const auto* q=x.declarator;const auto* init=x.initializer;
        if(!q||q->abstract||q->nested||q->attributes||!q->pointers.empty()||!q->suffixes.empty()||
           q->pack!=PackPosition::None||!plain_name(q->name)||q->name->global||q->name->components.size!=1||
           !init||init->kind!=InitializerKind::Assign||!init->arguments.empty()||!expected_true(init->expression))return nullptr;
        const auto* b=x.declared;const auto* v=b&&b->kind==BindingKind::Variable&&b->entity&&b->entity->kind==EntityKind::Variable?
            static_cast<const VariableEntity*>(b->entity):nullptr;
        if(!v||v->owner!=owner->scope||b->declared_in!=owner->scope||v->name!=q->name->last().identifier||
           !v->is_constexpr||!v->is_static||v->member||v->is_thread_local||v->is_extern||!const_bool(v->type)||
           !same_type(b->type,v->type))return nullptr;
        const auto* ne=graph_.names.find(owner->scope,v->name);
        return ne&&ne->value==b?v:nullptr;
    }
    bool type_only_expected_alternative(const TemplateDecl& t) {
        const auto* l=t.parameters;const auto* d=t.declaration;
        if(!l||l->parameters.size!=1||TemplateConstraint(t)||!d||d->kind!=DeclKind::Class)return false;
        const auto* wp=l->parameters[0];const auto& decl=static_cast<const ClassDecl&>(*d);
        const auto* w=decl.specifier.kind==DeclSpecKind::Class?decl.specifier.class_specifier:nullptr;
        if(!wp||!w||w->key!=TokenKind::KW_STRUCT||w->final||w->has_base_clause||!w->bases.empty()||
           w->attributes||w->pack||w->members.size!=6||!plain_name(w->name)||w->name->global||
           w->name->components.size!=1||!step(t.location))return false;
        const auto* cls=selector_definition(w,t.location);const auto* f=cls?cls->templ:nullptr;const auto* h=f?f->head:nullptr;
        if(!cls||!f||!h||f->definition!=w||f->role!=TemplateRole::Template||f->partials||f->partial_positions||
           f->explicit_specialization||f->explicit_instantiation||f->extern_instantiation||f->alias_stand_in||
           !cls->owner||cls->owner->kind!=ScopeKind::Namespace||!cls->scope||cls->scope->entity!=cls||
           !f->definition_parameters||cls->scope->parent!=f->definition_parameters||cls->name!=w->name->last().identifier||
           !cls->type||cls->type->kind!=TypeKind::Class||cls->type->entity!=cls||!checked_type(cls->type)||
           !cls->complete||!cls->empty||cls->anonymous||cls->dynamic||cls->polymorphic||cls->members||cls->member_count||
           cls->bases||cls->base_count||cls->dependent_bases||cls->user_declared_constructor||cls->inherits_constructors||
           cls->members_initialized||cls->pack||cls->packed||cls->may_alias||cls->alignment_request||
           h->count!=1||h->trailing_pack!=1||!h->parameters||
           !selector_type_head(wp,h->parameters[0],f->definition_parameters,0,false,
              h->defaults?h->defaults[0]:nullptr,h->default_values?h->default_values[0]:nullptr))return false;
        const auto* entry=graph_.names.find(cls->owner,cls->name);if(!entry||!entry->tag||!IsClassTemplate(entry->tag)||entry->tag->entity!=cls)return false;
        const auto* rt=cls->owner->parent;if(!rt||rt->kind!=ScopeKind::Namespace)return false;
        const auto* a0=expected_assert(w,0);const auto* a1=expected_assert(w,1);const auto* a2=expected_assert(w,2);
        const auto* a3=expected_assert(w,3);const auto* a4=expected_assert(w,4);
        if(!a0||!a1||!a2||!a3||!a4)return false;
        const auto* and1=expected_binary(a0->condition,TokenKind::OP_LAND);
        const auto* notref=and1?bare(and1->left):nullptr;
        if(!notref||notref->kind!=ExprKind::Unary||static_cast<const UnaryExpr*>(notref)->op!=TokenKind::OP_LNOT)return false;
        const auto* rn=expected_id(static_cast<const UnaryExpr*>(notref)->operand);
        const auto* sn=expected_id(and1->right);
        const auto* ref=expected_predicate(rn,rt,1,wp->name);const auto* same=expected_predicate(sn,rt,2,wp->name);
        const auto refi=reference_or_patterns_.find(ref);const auto samei=same_type_patterns_.find(same);
        if(refi==reference_or_patterns_.end()||samei==same_type_patterns_.end()||!samei->second.partial||
           rn->last().identifier!=trivial_copy_value_member(refi->second.bool_primary))return false;
        const auto* same_base=same_type_base(same,false);
        if(!same_base||sn->last().identifier!=trivial_copy_value_member(same_base->templ->pattern))return false;
        const auto& second=sn->components[0].arguments[1];
        const auto* cvn=second.type?transform_name(second.type):expected_id(second.expression);
        const auto* cv=transform_named_alias(cvn,rt);const auto cvi=cv_compositions_.find(cv);
        if(second.pack||cvi==cv_compositions_.end()||cvi->second.ref_first||
           !selector_written_type_arg(cvn->last().arguments[0],wp->name))return false;
        const auto* and2=expected_binary(a1->condition,TokenKind::OP_LAND);
        if(!and2||!expected_size_pattern(and2->left,wp->name,false)||!expected_size_pattern(and2->right,wp->name,true))return false;
        const auto* tr=bare(a2->condition);
        if(!tr||tr->kind!=ExprKind::BuiltinTrait)return false;
        const auto& tt=static_cast<const BuiltinTraitExpr&>(*tr);
        if(tt.trait!=GnuTrait::IsTriviallyCopyable||tt.types.size!=1||tt.operand||!expected_param_name(transform_name(tt.types[0]),wp->name))return false;
        const auto* copy=expected_noexcept(a3->condition);const auto* ass=expected_noexcept(a4->condition);
        const auto* op=copy?bare(copy->operand):nullptr;
        if(!op||op->kind!=ExprKind::FunctionalCast||!ass)return false;
        const auto& cast=static_cast<const FunctionalCastExpr&>(*op);
        if(cast.type.size!=1||cast.type[0].kind!=DeclSpecKind::Name||!expected_param_name(cast.type[0].name,wp->name)||
           cast.braced||cast.aggregate||cast.arguments.size!=1)return false;
        const auto* declval=expected_written_declval(cast.arguments[0],rt,wp->name,true);
        const auto* asign=expected_binary(ass->operand,TokenKind::OP_ASS,ExprKind::Assign);
        if(!declval||!asign||expected_written_declval(asign->left,rt,wp->name,false)!=declval||
           expected_written_declval(asign->right,rt,wp->name,true)!=declval)return false;
        const auto* valid=expected_valid_member(w,cls);
        if(!valid||!expected_alternative_patterns_.emplace(cls,ExpectedAlternativePattern{ref,same,cv,declval,valid,w}).second||
           !type_only_patterns_.insert(cls).second)return false;
        ++out_.expected_alternative_pattern_checks;return true;
    }
    bool expected_inherited(const Expr* e,const ClassEntity* cls,const ClassEntity* base,bool value) {
        e=bare(e);
        if(!base||!checked_inherited_predicate_value(cls,base,value)||!e||e->kind!=ExprKind::Id||
           !e->facts||!(e->facts->flags&kStaticConstant)||e->facts->value!=uint64_t(value))return false;
        const auto* f=base->templ;const auto* id=f?trivial_copy_value_member(f->pattern):nullptr;
        const auto* entry=id?graph_.names.find(base->scope,id):nullptr;const auto* v=entry?entry->value:nullptr;
        return v&&v->entity==e->facts->entity&&same_type(v->type,e->facts->type);
    }
    bool expected_concrete_predicates(const Expr* e,const ExpectedAlternativePattern& p,const Type* arg) {
        const auto* b=expected_binary(e,TokenKind::OP_LAND);const auto* l=b?bare(b->left):nullptr;
        if(!l||l->kind!=ExprKind::Unary||static_cast<const UnaryExpr*>(l)->op!=TokenKind::OP_LNOT)return false;
        const auto ri=reference_or_patterns_.find(p.ref_predicate);const auto ci=cv_compositions_.find(p.cv_transform);
        const auto si=same_type_patterns_.find(p.same_predicate);
        if(ri==reference_or_patterns_.end()||ci==cv_compositions_.end()||si==same_type_patterns_.end()||!si->second.partial)return false;
        const auto* ref=analyzer_.existing_unary_class_specialization(p.ref_predicate,arg);
        const auto* rf=ref?ref->templ:nullptr;
        if(!rf||rf->pattern!=p.ref_predicate||rf->argument_count!=1||!rf->arguments||!same_type(rf->arguments[0],arg)||
           !reference_or_concrete_operand(ri->second.left,arg,false)||!reference_or_concrete_operand(ri->second.right,arg,false))return false;
        const auto* rb=same_type_base(ref,false,true);
        if(!rb||rb->templ->pattern!=ri->second.bool_primary||!expected_inherited(static_cast<const UnaryExpr*>(l)->operand,ref,rb,false))return false;
        const auto* cv=analyzer_.existing_unary_class_specialization(p.cv_transform,arg);const auto* cf=cv?cv->templ:nullptr;
        const auto* ce=cv&&cv->scope?graph_.names.find(cv->scope,ci->second.member):nullptr;const auto* cb=ce?ce->type:nullptr;
        if(!cf||cf->pattern!=p.cv_transform||cf->argument_count!=1||!cf->arguments||!same_type(cf->arguments[0],arg)||
           !cb||cb->kind!=BindingKind::TypeAlias||!cb->entity||cb->entity->owner!=cv->scope||cb->declared_in!=cv->scope||
           !same_type(cb->type,arg)||!same_type(cb->entity->type,cb->type))return false;
        // Actual selected inherited true member is tied to the concrete same
        // specialization by its existing typed Id and canonical arguments.
        const auto* right=bare(b->right);const auto* n=right?expected_id(right):nullptr;
        if(!n||!right->facts||!right->facts->entity)return false;
        const auto* same=analyzer_.existing_binary_class_specialization(p.same_predicate,arg,cb->type);
        const auto* sf=same?same->templ:nullptr;
        if(!sf||sf->pattern!=p.same_predicate||sf->partial!=si->second.partial||sf->argument_count!=2||!sf->arguments||
           !same_type(sf->arguments[0],arg)||!same_type(sf->arguments[1],cb->type))return false;
        return expected_inherited(right,same,same_type_base(same,true),true);
    }
    bool expected_concrete_layout(const Expr* e,const ClassEntity* cls,const Type* arg,bool align) {
        const auto* b=expected_binary(e,TokenKind::OP_LE);const auto* l=b?bare(b->left):nullptr;
        const auto* q=l?graph_.expected_alternative_observations.layout(l):nullptr;const auto limit=align?16u:64u;
        const auto* lit=b?bare(b->right):nullptr;
        return l&&q&&q->owner==cls&&same_type(q->operand,arg)&&q->bits&&q->bits<=limit&&l->facts&&
            same_type(l->facts->type,q->result)&&l->facts->value==q->bits&&lit&&lit->facts&&lit->facts->value==limit&&
            (align?l->kind==ExprKind::TypeTrait:l->kind==ExprKind::Sizeof);
    }
    bool expected_concrete_declval(const Expr* e,const FunctionEntity* primary,const Type* arg,bool cv) {
        e=bare(e);if(!e||e->kind!=ExprKind::Call||!e->facts||!e->facts->entity||e->facts->entity->kind!=EntityKind::Function)return false;
        const auto& c=static_cast<const CallExpr&>(*e);const auto* f=static_cast<const FunctionEntity*>(e->facts->entity);
        const auto* result=f->type?f->type->element:nullptr;
        const auto* ref=f->templ&&f->templ->arguments?f->templ->arguments[0]:nullptr;
        return c.arguments.empty()&&f->primary==primary&&f->instantiated&&!f->defined&&!f->body&&!f->definition_demanded&&f->nothrow&&
            f->type&&f->type->kind==TypeKind::Function&&!f->type->param_count&&!f->type->variadic&&
            ref&&ref->kind==TypeKind::LValueReference&&result&&same_type(result,ref)&&ref->element&&
            same_type(ref->element->unqualified,arg)&&ref->element->cv==(cv?kConst:0)&&
            e->facts->category==ValueCategory::LValue&&same_type(e->facts->type,ref->element);
    }
    bool expected_concrete_noexcept(const Expr* e,const FunctionEntity* primary,const Type* arg,bool assign) {
        const auto* n=expected_noexcept(e);if(!n||!n->facts||!(n->facts->flags&kFolded)||n->facts->value!=1||
           n->facts->category!=ValueCategory::PRValue||!n->facts->type||
           n->facts->type->kind!=TypeKind::Fundamental||n->facts->type->fundamental!=FundamentalType::Bool)return false;
        const auto* op=bare(n->operand);if(!op||!op->facts||!op->facts->type||!same_type(op->facts->type->unqualified,arg))return false;
        if(assign) {
            const auto* a=expected_binary(op,TokenKind::OP_ASS,ExprKind::Assign);
            if(!a||!expected_concrete_declval(a->left,primary,arg,false)||!expected_concrete_declval(a->right,primary,arg,true))return false;
        }else {
            if(op->kind!=ExprKind::FunctionalCast)return false;
            const auto& a=static_cast<const FunctionalCastExpr&>(*op);
            if(a.arguments.size!=1||!expected_concrete_declval(a.arguments[0],primary,arg,true))return false;
        }
        if(arg->kind!=TypeKind::Class)return !op->facts->entity;
        const auto* fn=op->facts->entity&&op->facts->entity->kind==EntityKind::Function?
            static_cast<const FunctionEntity*>(op->facts->entity):nullptr;
        return fn&&fn->owner&&fn->owner->entity==arg->entity&&fn->trivial&&!fn->deleted&&
            fn->copy_kind==(assign?CopyKind::CopyAssignment:CopyKind::CopyConstructor);
    }
    bool type_only_expected_alternative_concrete_alias(const Binding* binding) {
        const auto* ty=binding?binding->type:nullptr;
        const auto* cls=ty&&ty->kind==TypeKind::Class&&!ty->cv&&ty->entity&&ty->entity->kind==EntityKind::Class?
            static_cast<const ClassEntity*>(ty->entity):nullptr;
        const auto* f=cls?cls->templ:nullptr;
        if(!f||f->role!=TemplateRole::Specialization||f->dependent||f->partial||f->explicit_specialization||
           f->explicit_instantiation||f->extern_instantiation||f->alias_stand_in||f->argument_count!=1||!f->arguments||
           !binding->declared_in||binding->declared_in->kind!=ScopeKind::Namespace||!binding->entity||
           binding->entity->owner!=binding->declared_in||!same_type(ty,cls->type)||!cls->complete||!cls->empty||
           cls->members||cls->member_count||cls->bases||cls->base_count||cls->dynamic||cls->polymorphic)return false;
        const auto pi=expected_alternative_patterns_.find(f->pattern);if(pi==expected_alternative_patterns_.end())return false;
        const auto& p=pi->second;const auto* arg=f->arguments[0];
        if(!arg||arg->cv||reference(arg)||IsVoid(arg)||!trivial_copy_operand(arg)||
           (arg->kind!=TypeKind::Fundamental&&arg->kind!=TypeKind::Class))return false;
        const auto* observed=graph_.expected_alternative_observations.copy(cls);
        if(!observed||observed->pattern!=p.written||!observed->concrete||observed->concrete==p.written)return false;
        const StaticAssertDecl* actual[5]={};
        uint64_t assert_demands=0,assert_consumed=0;
        for(uint32_t i=0;i<5;++i) {
            const auto* written=expected_assert(p.written,i);actual[i]=expected_assert(observed->concrete,i);
            const auto* fact=actual[i]?graph_.expected_alternative_observations.assertion(actual[i]):nullptr;
            if(!written||!fact||fact->owner!=cls||fact->original!=written||fact->concrete!=actual[i]||written==actual[i]||
               !fact->result||fact->result->kind!=TypeKind::Fundamental||fact->result->fundamental!=FundamentalType::Bool||
               fact->result->cv||fact->bits!=1||fact->new_demands>2||!step(actual[i]->location))return false;
            if(fact->consumed>2||(i&&fact->consumed))return false;
            assert_demands+=fact->new_demands;assert_consumed+=fact->consumed;
        }
        if(!expected_concrete_predicates(actual[0]->condition,p,arg))return false;
        const auto* tested=expected_binary(actual[0]->condition,TokenKind::OP_LAND);
        const auto* neg=tested?bare(tested->left):nullptr;
        const auto* left=neg&&neg->kind==ExprKind::Unary?bare(static_cast<const UnaryExpr*>(neg)->operand):nullptr;
        const auto* right=tested?bare(tested->right):nullptr;
        const auto* vleft=left&&left->facts&&left->facts->entity&&left->facts->entity->kind==EntityKind::Variable?
            static_cast<const VariableEntity*>(left->facts->entity):nullptr;
        const auto* vright=right&&right->facts&&right->facts->entity&&right->facts->entity->kind==EntityKind::Variable?
            static_cast<const VariableEntity*>(right->facts->entity):nullptr;
        const auto* first_assert=graph_.expected_alternative_observations.assertion(actual[0]);
        if(!vleft||!vright||vleft==vright||!vleft->templ||!vright->templ||!first_assert||
           (first_assert->consumed&&first_assert->consumed_first!=vleft&&first_assert->consumed_first!=vright)||
           (first_assert->consumed==2&&(first_assert->consumed_second!=vleft&&first_assert->consumed_second!=vright)))return false;
        const auto* both=expected_binary(actual[1]->condition,TokenKind::OP_LAND);
        if(!both||!expected_concrete_layout(both->left,cls,arg,false)||!expected_concrete_layout(both->right,cls,arg,true))return false;
        const auto* folded=graph_.trivial_copy_observations.find_fold(bare(actual[2]->condition));
        if(!folded||!same_type(folded->operand,arg)||folded->bits!=1||!folded->result||
           folded->result->kind!=TypeKind::Fundamental||folded->result->fundamental!=FundamentalType::Bool||
           !expected_concrete_noexcept(actual[3]->condition,p.declval,arg,false)||
           !expected_concrete_noexcept(actual[4]->condition,p.declval,arg,true))return false;
        const auto* valid=expected_valid_member(observed->concrete,cls);
        if(!valid||!valid->templ||valid->templ->pattern!=p.valid||valid->templ->explicit_definition||
           valid->constant!=ConstantState::Value||valid->value.bits!=1||!same_type(valid->value.type,valid->type->unqualified))return false;
        const auto* bound=graph_.expected_alternative_observations.value(valid);
        if(!bound||bound->variable!=valid||bound->bits!=2||!bound->id||!bound->id->facts||
           bound->id->facts->entity!=valid||!(bound->id->facts->flags&kStaticConstant)||bound->id->facts->value!=1||
           !same_type(bound->id->facts->type,valid->type)||bound->new_demands>4||bound->consumed>1||
           (bound->consumed&&bound->consumed_member!=valid))return false;
        ++out_.expected_alternative_concrete_checks;out_.expected_alternative_assert_checks+=5;++out_.expected_alternative_value_checks;
        out_.expected_alternative_assert_demands+=assert_demands;out_.expected_alternative_value_demands+=bound->new_demands;
        out_.expected_alternative_assert_consumed+=assert_consumed;out_.expected_alternative_value_consumed+=bound->consumed;
        if(assert_demands||bound->new_demands||valid->templ->demanded||vleft->templ->demanded||vright->templ->demanded) {
            unknown(actual[0]->location,"expected alternative type-only constraint retains actual static storage demand");
        }
        return true;
    }
