// SPDX-License-Identifier: Apache-2.0
// Two bounded, statement-free classification forms. Neither supplies a
// runtime witness. In particular, the length test below does not establish
// provenance or extent of its pointer argument. No call or address is allowed.
    struct PredicateSet {
        std::array<bool,256> labels{};
        unsigned points=0,ranges=0;
    };
    bool predicate_bound(const Query& q,const Expr* e,TokenKind op,unsigned& value) {
        const auto* b=query_binary(q,e,op);
        if(!b||!query_name(q,b->left,q.arg,QueryAtom::Enum,QueryAtom::Enum)||
           !b->right||!b->right->facts||b->right->facts->value>255)return false;
        value=static_cast<unsigned>(b->right->facts->value);
        return query_label(q,b->right,false,value);
    }
    // A disjunction of disjoint singleton tests and inclusive, increasing
    // intervals. Verify both operands of every short-circuit expression, even
    // when its result might be folded. A lone comparison keeps its previous
    // ordinary checked-function and ABI obligations.
    bool predicate_disjunction(const Query& q,const Expr* e,PredicateSet& set,unsigned depth) {
        using A=QueryAtom;
        using K=TokenKind;
        if(depth>64||!e||set.points+set.ranges>=64)return false;
        if(const auto* split=query_binary(q,e,K::OP_LOR,A::Bool,A::Bool,!depth))
            return predicate_disjunction(q,split->left,set,depth+1)&&
                predicate_disjunction(q,split->right,set,depth+1);
        if(!depth)return false;
        unsigned lo=0,hi=0;
        if(e->kind==ExprKind::Paren) {
            if(!query_node(q,e,ExprKind::Paren,A::Bool,A::Bool))return false;
            const auto* band=query_binary(q,static_cast<const ParenExpr*>(e)->inner,K::OP_LAND);
            if(!band||!predicate_bound(q,band->left,K::OP_GE,lo)||
               !predicate_bound(q,band->right,K::OP_LE,hi)||lo>=hi)return false;
            ++set.ranges;
        }else {
            if(!predicate_bound(q,e,K::OP_EQ,lo))return false;
            hi=lo;
            ++set.points;
        }
        for(unsigned i=lo;i<=hi;++i) {
            if(!step(e->location)||set.labels[i])return false;
            set.labels[i]=true;
        }
        return true;
    }

    bool predicate_char(const Expr* e,bool literal) {
        if(!e||!e->facts||!step(e->location))return false;
        const auto* x=e->facts;
        const auto* t=x->type;
        const auto* c=x->conversion;
        if(x->entity||x->flags||!checked_type(t)||t->dependence==2||t->target!=target_model::Target::Linux||
           t->cv!=(literal?0:kConst)||t->kind!=TypeKind::Fundamental||t->fundamental!=FundamentalType::Char||
           !pair_standard(c)||c->constructor||c->argument||c->rvalue_reference||c->initialization||
           c->second!=ValueConversion::IntegralPromotion||!int32(c->target)||!same_type(c->target,c->result))
            return false;
        if(!literal)return e->kind==ExprKind::Subscript&&x->category==ValueCategory::LValue&&
            c->first==LvalueTransform::LvalueToRvalue;
        if(e->kind!=ExprKind::Literal||x->category!=ValueCategory::PRValue||c->first!=LvalueTransform::None||
           !x->value||x->value>127)return false;
        const auto& l=static_cast<const LiteralExpr&>(*e);
        return !l.bit_int&&!l.floating&&!l.imaginary&&!l.has_string_value;
    }
    bool predicate_read(const Query& q,const Expr* e,TokenKind op,unsigned& bound) {
        const auto* b=query_binary(q,e,op);
        if(!b||!predicate_char(b->left,false)||!predicate_char(b->right,true))return false;
        bound=static_cast<unsigned>(b->right->facts->value);
        const auto& r=static_cast<const SubscriptExpr&>(*b->left);
        return !r.extended_subscript&&r.multi_arguments.empty()&&
            query_name(q,r.base,q.arg,QueryAtom::Read,QueryAtom::Read)&&query_number(q,r.index,0,QueryAtom::Int);
    }
    bool predicate_guarded_pair(const Query& q,const Expr* e) {
        using A=QueryAtom;
        using K=TokenKind;
        const auto* all=query_binary(q,e,K::OP_LAND,A::Bool,A::Bool,true);
        const auto* prefix=all?query_binary(q,all->left,K::OP_LAND):nullptr;
        const auto* guard=prefix?query_binary(q,prefix->left,K::OP_NE):nullptr;
        unsigned lo=0,hi=0;
        return guard&&query_name(q,guard->left,q.size,A::Uint,A::Uint)&&query_number(q,guard->right,0,A::Uint)&&
            predicate_read(q,prefix->right,K::OP_GE,lo)&&predicate_read(q,all->right,K::OP_LE,hi)&&lo<hi;
    }
    bool predicate_count_name(const DeclSpecifier& spec,const Type* t,const Scope* scope) {
        if(!uint32(t)||t->cv||!checked_type(t)||t->target!=target_model::Target::Linux)return false;
        if(search_word(spec,TokenKind::KW_UNSIGNED))return true;
        if(spec.kind!=DeclSpecKind::Name||!plain_name(spec.name)||spec.name->qualified())return false;
        const auto* n=spec.name->last().identifier;
        const auto* slot=graph_.names.find(scope,n);
        if(!slot&&scope!=graph_.global)slot=graph_.names.find(graph_.global,n);
        const auto* b=slot?slot->type:nullptr;
        return b&&!slot->value&&!slot->tag&&!slot->functions&&b->name==n&&b->kind==BindingKind::TypeAlias&&
            !b->hidden&&!b->invisible&&binding_identity(b)&&same_type(b->type,t);
    }
    bool predicate_scope(const FunctionDecl& d,const FunctionEntity* f,const Scope* scope) {
        const auto* n=scope->directives;
        if(!n)return true;
        // The final global scope can include the implicit directive for a
        // *later* unnamed namespace. It was invisible to this non-template,
        // single-return definition. Require its actual ordinal after both
        // the declaration and all parameters. Never ignore earlier directives.
        if(scope!=graph_.global||n->next||!n->scope||n->scope->kind!=ScopeKind::Namespace||
           n->scope->parent!=scope||!n->scope->entity||n->scope->entity->kind!=EntityKind::Namespace||
           !d.declared->ordinal||n->ordinal<=d.declared->ordinal)return false;
        const auto* ns=static_cast<const NamespaceEntity*>(n->scope->entity);
        if(ns->owner!=scope||ns->scope!=n->scope||ns->name||!ns->internal||ns->is_inline)return false;
        for(const auto* b=f->scope->bindings;b;b=b->next)
            if(!step(d.location)||!b->ordinal||n->ordinal<=b->ordinal)return false;
        return true;
    }
    bool dormant_predicate(const FunctionDecl& d,const FunctionEntity* f,const Scope* scope) {
        if(!dormant_query_declaration(d,f,scope)||!pair_bool(f->type->canonical->element)||
           !predicate_scope(d,f,scope)||
           f->demand_node||f->odr_use_observations||f->definition_demanded||f->exception_spec||
           graph_.symbol_attributes(f)||d.body.body->items.size!=1||!d.declarator->pointers.empty()||
           d.specifiers.size!=2||!search_word(d.specifiers[0],TokenKind::KW_INLINE)||
           !search_word(d.specifiers[1],TokenKind::KW_BOOL)||out_.dormant_predicates.size()>=256)return false;
        const auto* item=d.body.body->items[0];
        const auto* e=inert_return(item);
        if(!e||item->selection_init)return false;
        const auto* sig=f->type->canonical;
        const bool bytes=sig->param_count==2;
        Query q;
        q.f=f;
        auto* b=f->scope->bindings;
        for(unsigned i=0;i<sig->param_count;++i) {
            const auto* t=sig->params[i];
            const auto* param=f->parameters->parameters[i];
            const auto* a=param?param->declarator:nullptr;
            if(!param||param->explicit_object||param->default_argument||!a||!plain_name(a->name)||a->name->qualified()||
               !exchange_parameter(f->scope,b,a->name->last().identifier,t)||!binding_identity(b)||
               b->hidden||b->invisible||b->introduced_by_using)return false;
            const auto& spec=param->specifiers;
            if(!bytes) {
                if(!enum_type(t)||!search_scalar_declarator(a)||spec.size!=1||
                   spec[0].kind!=DeclSpecKind::Name||!expected_param_name(spec[0].name,t->entity->name)||
                   t->entity->owner!=scope)return false;
                q.key=static_cast<const EnumEntity*>(t->entity);
            }else if(!i) {
                if(!cast_reference_declarator(a,TokenKind::OP_STAR,false,false)||
                   !search_specifiers(spec,SearchType::Read)||!query_type(q,t,QueryAtom::Read))return false;
            }else if(!search_scalar_declarator(a)||spec.size!=1||!predicate_count_name(spec[0],t,scope))return false;
            if(i)q.size=b->entity;else q.arg=b->entity;
            b=b->next;
        }
        if(b)return false;
        if(bytes) {
            if(!predicate_guarded_pair(q,e))return false;
            out_.dormant_guarded_reads+=2;
        } else {
            PredicateSet set;
            if(!predicate_disjunction(q,e,set,0))return false;
            ++out_.dormant_enum_unions;
            out_.dormant_enum_points+=set.points;
            out_.dormant_enum_ranges+=set.ranges;
        }
        out_.dormant_predicates.push_back(f);
        return true;
    }
    bool audit_dormant_predicates() {
        if(out_.dormant_predicates.empty())return true;
        std::unordered_set<const FunctionEntity*> checked;
        for(const auto* f:out_.dormant_predicates)
            if(!f||!step(UINT32_MAX)||f->demand_node||f->odr_use_observations||f->definition_demanded||
               f->used||definitions_.contains(f)||!checked.insert(f).second)return false;
        const auto clean=[&](const DemandList* n) {
            for(;n;n=n->next)if(!step(UINT32_MAX)||checked.contains(n->function))return false;
            return true;
        };
        if(!clean(graph_.root_demands))return false;
        for(const auto* f:order_)if(!step(UINT32_MAX)||!clean(f->demands))return false;
        for(const auto& witness:graph_.constant_call_proofs)
            if(!step(UINT32_MAX)||checked.contains(witness.function))return false;
        return true;
    }
