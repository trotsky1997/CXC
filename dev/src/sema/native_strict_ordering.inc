// SPDX-License-Identifier: Apache-2.0
// Single-byte constant objects. An explicit empty tag takes the integer
// zero. A signed comparison category has one private field, four values
// and a complete, unused set of comparisons. Neither rule admits runtime
// construction or the use of a friend from a live body.
    struct TinyObjects {
        const ClassEntity* zero=nullptr;
        const ClassEntity* category=nullptr;
        const VariableEntity* field=nullptr;
        const VariableEntity* values[4]{};
        const FunctionEntity* category_ctor=nullptr;
        unsigned definitions=0;
        std::unordered_map<const ClassEntity*,const FunctionEntity*> tags;
        std::unordered_set<const ClassEntity*> defined;
        std::unordered_set<const FunctionEntity*> bodies;
        std::unordered_map<const FunctionEntity*,const FunctionEntity*> copies;
        std::vector<const VariableEntity*> tags_to_emit;
    } tiny_;

    static bool ordering_byte(const Type* t) {
        return t&&t->kind==TypeKind::Fundamental&&t->fundamental==FundamentalType::SignedChar&&
            t->target==target_model::Target::Linux&&!t->cv;
    }
    bool ordering_parameter(const FunctionEntity* f,const Binding* b,const Type* t) {
        if(!b||b->kind!=BindingKind::Parameter||b->declared_in!=(b->name?f->scope:nullptr)||
           b->introduced_by_using||
           b->dependent||!b->entity||b->entity->kind!=EntityKind::Parameter||b->entity->owner!=f->scope||
           b->name!=b->entity->name||!binding_identity(b)||!same_type(b->type,t))return false;
        const unsigned i=b==f->scope->bindings?0u:1u;
        if(i>=f->parameters->parameters.size||!f->parameters->parameters[i])return false;
        const auto* written=f->parameters->parameters[i]->declarator;
        if(!b->name)return !written||!written->name;
        if(!written||!expected_param_name(written->name,b->name))return false;
        const auto* entry=graph_.names.find(f->scope,b->name);
        return entry&&entry->value==b;
    }
    enum class TinyKind { Zero, Tag, Category };
    bool tiny_constructor(const ClassEntity* c,const Decl* item,TinyKind kind) {
        if(!item||item->kind!=DeclKind::SpecialMember)return false;
        const auto& d=static_cast<const SpecialMemberDecl&>(*item);
        const auto* b=d.declared;
        const auto* f=function(b);
        const auto* q=d.declarator;
        const bool field=kind==TinyKind::Category;
        const bool zero=kind==TinyKind::Zero;
        if(!d.definition||d.initializer||d.attributes||!d.body.body||d.body.try_block||d.body.reserved_call||
           !d.body.body->items.empty()||bool(d.body.ctor_initializer)!=field||
           d.specifiers.size!=(zero?1u:2u)||(!zero&&!search_word(d.specifiers[0],TokenKind::KW_EXPLICIT))||
           !search_word(d.specifiers[zero?0:1],TokenKind::KW_CONSTEXPR)||!q||q->attributes||q->nested||
           q->abstract||q->pack!=PackPosition::None||q->name!=d.name||!expected_param_name(d.name,c->name)||
           !q->pointers.empty()||q->suffixes.size!=1)return false;
        if(!f||!b||b->access!=(field?Access::Private:Access::Public)||!binding_identity(b)||
           b->declared_in!=c->scope||b->introduced_by_using||f->owner!=c->scope||!f->constructor||
           !f->has_implicit_object()||f->is_virtual||f->is_explicit==zero||!f->defined||!f->is_inline||
           !f->is_constexpr||f->is_consteval||!f->inline_member||!f->nothrow||f->noexcept_pending||
           f->used||f->deleted||f->implicit||f->defaulted||f->templated||f->instantiated||f->contracts||
           f->body!=&d.body||!f->scope||f->scope->entity!=f||f->demands||f->default_arguments||
           f->delegation||!explicit_abi_supported(f)||!checked_type(f->type))return false;
        const auto& suffix=q->suffixes[0];
        const auto* sig=f->type->canonical;
        if(!sig||sig->kind!=TypeKind::Function||sig->param_count!=1||!sig->params||sig->variadic||
           !IsVoid(sig->element)||suffix.kind!=DeclaratorSuffixKind::Function||!f->parameters||
           suffix.parameters!=f->parameters||f->parameters->has_defaults||f->parameters->ellipsis||
           f->parameters->parameters.size!=1||suffix.qualifiers.size!=1||
           suffix.qualifiers[0].kind!=FunctionQualifierKind::Noexcept||suffix.qualifiers[0].has_operand)return false;
        const auto* t=sig->params[0];
        const auto* p=f->scope->bindings;
        if(!ordering_parameter(f,p,t)||p->next||!checked_type(t)||t->cv)return false;
        if(zero) {
            if(tiny_.zero||t->kind!=TypeKind::Pointer||!same_type(t->element,c->type)||p->name)return false;
            tiny_.zero=c;
        }else if(!field) {
            if(!int32(t)||p->name||!tiny_.tags.emplace(c,f).second)return false;
        }else {
            if(!ordering_byte(t)||!p->name||d.body.ctor_initializer->initializers.size!=1)return false;
            const auto& init=d.body.ctor_initializer->initializers[0];
            if(init.braced||init.list||init.pack||init.arguments.size!=1||
               !expected_param_name(init.name,tiny_.field->name))return false;
            const auto* e=init.arguments[0];
            if(!e||e->kind!=ExprKind::Id||!e->facts||e->facts->entity!=p->entity||
               e->facts->category!=ValueCategory::LValue||e->facts->flags||!same_type(e->facts->type,t)||
               !expected_param_name(static_cast<const IdExpr*>(e)->name,p->name)||
               !pair_conversion(e,LvalueTransform::LvalueToRvalue,true))return false;
            tiny_.category_ctor=f;
        }
        return tiny_.bodies.insert(f).second;
    }

    bool ordering_field(const Expr* e,const Binding* param) {
        if(!e||e->kind!=ExprKind::Member||!e->facts||e->facts->entity!=tiny_.field||
           e->facts->flags||!ordering_byte(e->facts->type)||e->facts->category!=ValueCategory::LValue)
            return false;
        const auto* c=e->facts->conversion;
        if(!pair_standard(c)||c->constructor||c->argument||c->initialization||c->qualification||
           c->first!=LvalueTransform::LvalueToRvalue||c->second!=ValueConversion::IntegralPromotion||
           !int32(c->target))return false;
        const auto& m=static_cast<const MemberExpr&>(*e);
        const auto* base=m.base;
        return m.op==TokenKind::OP_DOT&&expected_param_name(m.member,tiny_.field->name)&&base&&
            base->kind==ExprKind::Id&&base->facts&&base->facts->entity==param->entity&&
            !base->facts->conversion&&!base->facts->flags&&base->facts->category==ValueCategory::LValue&&
            same_type(base->facts->type,tiny_.category->type)&&
            expected_param_name(static_cast<const IdExpr*>(base)->name,param->name);
    }
    bool ordering_test(const Expr* e,TokenKind op,const Binding* input,const Binding* second,bool returned) {
        if(!search_value(e,ExprKind::Binary,SearchType::Bool,ValueCategory::PRValue,SearchType::Bool,returned))
            return false;
        const auto& cmp=static_cast<const BinaryExpr&>(*e);
        if(cmp.op!=op||!ordering_field(cmp.left,input))return false;
        if(second)return ordering_field(cmp.right,second);
        return search_value(cmp.right,ExprKind::Literal,SearchType::Int,ValueCategory::PRValue,
                            SearchType::Int,false,nullptr,true)&&!cmp.right->facts->value;
    }
    bool ordering_value_id(const Expr* e,unsigned index) {
        const auto* v=tiny_.values[index];
        return e&&e->kind==ExprKind::Id&&e->facts&&e->facts->entity==v&&!e->facts->flags&&
            !e->facts->conversion&&e->facts->category==ValueCategory::LValue&&same_type(e->facts->type,v->type)&&
            expected_param_name(static_cast<const IdExpr*>(e)->name,v->name);
    }
    bool ordering_copy(const FunctionEntity* f,const Expr* e,const Binding* input,bool reverse) {
        const auto* t=tiny_.category->type;
        if(!e||!e->facts||!e->facts->type||e->facts->flags||!same_type(e->facts->type->unqualified,t))return false;
        const auto* x=e->facts->conversion;
        if(!x||!x->initialization||!x->constructor||!x->argument||!same_type(x->target,t))return false;
        const auto* ctor=x->constructor;
        if(!ctor->constructor||!ctor->trivial||!ctor->implicit||ctor->used||ctor->deleted||
           ctor->owner!=tiny_.category->scope||!explicit_abi_supported(ctor)||
           !tiny_.copies.emplace(f,ctor).second)return false;
        if(!tiny_.bodies.insert(ctor).second)return false;
        if(!reverse)return e->kind==ExprKind::Id&&e->facts->entity==input->entity&&
            e->facts->category==ValueCategory::XValue&&!e->facts->type->cv&&
            expected_param_name(static_cast<const IdExpr*>(e)->name,input->name);
        if(e->kind!=ExprKind::Conditional||e->facts->category!=ValueCategory::LValue||
           e->facts->type->cv!=kConst)return false;
        const auto& outer=static_cast<const ConditionalExpr&>(*e);
        const auto* tail=outer.else_expr;
        if(!ordering_test(outer.condition,TokenKind::OP_LT,input,nullptr,false)||
           !ordering_value_id(outer.then_expr,3)||!tail||tail->kind!=ExprKind::Conditional||
           !tail->facts||tail->facts->conversion||tail->facts->flags||
           tail->facts->category!=ValueCategory::LValue||!same_type(e->facts->type,tail->facts->type))
            return false;
        const auto& inner=static_cast<const ConditionalExpr&>(*tail);
        return ordering_test(inner.condition,TokenKind::OP_GT,input,nullptr,false)&&
            ordering_value_id(inner.then_expr,0)&&ordering_value_id(inner.else_expr,1);
    }
    bool ordering_friend(const Decl* item,unsigned index) {
        // Class/class equality, both orders of equality with zero, four
        // ordered relations in each direction, then the two three-way forms.
        static constexpr TokenKind ops[]={
            TokenKind::OP_EQ,TokenKind::OP_EQ,TokenKind::OP_EQ,
            TokenKind::OP_LT,TokenKind::OP_LE,TokenKind::OP_GT,TokenKind::OP_GE,
            TokenKind::OP_LT,TokenKind::OP_LE,TokenKind::OP_GT,TokenKind::OP_GE,
            TokenKind::OP_SPACESHIP,TokenKind::OP_SPACESHIP};
        if(!item||item->kind!=DeclKind::Function||index>=13||!step(item->location))return false;
        const auto& d=static_cast<const FunctionDecl&>(*item);
        const auto* f=function(d.declared);
        const auto* c=tiny_.category;
        if(!f||f->owner!=c->owner||f->member||!f->is_operator||f->operator_token!=ops[index]||
           f->used||f->odr_use_observations||f->is_static||!f->inline_member||!f->is_constexpr||
           f->contracts||f->is_consteval||!f->befriending||f->befriending->entity!=c||f->befriending->next||
           f->c_linkage||f->internal_linkage||f->is_virtual||f->always_inline||f->gnu_inline||
           !byte_definition(d,f)||d.body.body->items.size!=1||!tiny_.bodies.insert(f).second)return false;
        const bool reverse=index==2||(index>=7&&index<=10)||index==12;
        const auto* t=f->type->canonical;
        const auto* lhs=f->scope->bindings;
        const auto* rhs=lhs?lhs->next:nullptr;
        if(t->param_count!=2||!t->params||!rhs||rhs->next||!ordering_parameter(f,lhs,t->params[0])||
           !ordering_parameter(f,rhs,t->params[1])||!same_type(t->params[0],reverse?tiny_.zero->type:c->type)||
           !same_type(t->params[1],reverse||!index?c->type:tiny_.zero->type)||
           bool(lhs->name)==reverse||bool(rhs->name)!=bool(reverse||!index))return false;
        const auto* e=inert_return(d.body.body->items[0]);
        const auto* input=reverse?rhs:lhs;
        if(index>=11)return same_type(t->element,c->type)&&ordering_copy(f,e,input,reverse);
        if(!search_type(t->element,SearchType::Bool)||f->demands)return false;
        const auto op=reverse&&index>=7?ops[index<9?index+2:index-2]:ops[index];
        return ordering_test(e,op,input,index?nullptr:rhs,true);
    }
    bool ordering_declaration(const ClassEntity* c,const Decl* item,unsigned index) {
        if(!item||item->kind!=DeclKind::Simple)return false;
        const auto& d=static_cast<const SimpleDecl&>(*item);
        const bool field=index==0;
        if(d.decomposition||d.attributes||d.declarators.size!=1||d.declarators[0].initializer)return false;
        const auto* b=d.declarators[0].declared;
        const auto* q=d.declarators[0].declarator;
        if(!b||!b->entity||b->entity->kind!=EntityKind::Variable||b->kind!=BindingKind::Variable||
           b->declared_in!=c->scope||b->entity->owner!=c->scope||b->introduced_by_using||
           !binding_identity(b)||b->access!=(field?Access::Private:Access::Public)||
           !search_scalar_declarator(q)||!expected_param_name(q->name,b->name))return false;
        const auto* entry=graph_.names.find(c->scope,b->name);
        const auto* v=static_cast<const VariableEntity*>(b->entity);
        // A static member's later definition replaces its declaration in
        // lookup. Both bindings must still denote the same class member.
        if(!entry||!entry->value||entry->value->entity!=v||entry->value->declared_in!=c->scope||
           !binding_identity(entry->value)||(field&&entry->value!=b)||
           b->name!=v->name||v->is_mutable||v->bit_field||
           v->is_thread_local||v->member_initializer||v->member!=field||v->is_static==field)return false;
        if(field) {
            if(!v->data_member||v->data_member!=c->members||v->data_member->overlapping||
               v->data_member->packed||!ordering_byte(v->type)||d.specifiers.size!=2||
               !search_word(d.specifiers[0],TokenKind::KW_SIGNED)||
               !search_word(d.specifiers[1],TokenKind::KW_CHAR))return false;
            tiny_.field=v;
        }else {
            if(v->data_member||!v->type||v->type->cv!=kConst||!same_type(v->type->unqualified,c->type)||
               d.specifiers.size!=3||!search_word(d.specifiers[0],TokenKind::KW_STATIC)||
               !search_word(d.specifiers[1],TokenKind::KW_CONST)||d.specifiers[2].kind!=DeclSpecKind::Name||
               !expected_param_name(d.specifiers[2].name,c->name))return false;
            tiny_.values[index-1]=v;
        }
        return true;
    }
    bool tiny_class(const ClassDecl& d,const Scope* owner) {
        if(!tag_mode(owner)||d.specifier.kind!=DeclSpecKind::Class)return false;
        const auto* w=d.specifier.class_specifier;
        if(!w||!plain_name(w->name)||w->name->qualified()||w->name->typename_keyword||
           w->final||w->attributes||w->storage||w->pack||w->has_base_clause||!w->bases.empty())return false;
        const bool category=w->key==TokenKind::KW_CLASS;
        if(category?(w->members.size!=20||!tiny_.zero||tiny_.category):
           (w->key!=TokenKind::KW_STRUCT||w->members.size!=1||!w->members[0]||
            w->members[0]->kind!=DeclKind::SpecialMember))return false;
        const auto* slot=graph_.names.find(owner,w->name->last().identifier);
        const auto* b=slot?slot->tag:nullptr;
        if(!b||!b->entity||b->entity->kind!=EntityKind::Class||b->declared_in!=owner||
           slot->type!=b||slot->value||b->introduced_by_using||b->hidden||b->invisible||
           !binding_identity(b)||!isolated_at(owner,b->ordinal))return false;
        const auto* c=static_cast<const ClassEntity*>(b->entity);
        if(c->name!=b->name||c->owner!=owner||c->key!=w->key||!c->scope||c->scope->entity!=c||
           c->scope->parent!=owner||c->scope->directives||c->storage||c->templ||!c->complete||
           c->anonymous||c->dynamic||c->empty==category||c->polymorphic||c->member_count!=unsigned(category)||
           c->dependent_bases||c->bases||c->base_count||c->has_conversion_functions||
           !c->user_declared_constructor||c->inherits_constructors||c->alignment_request||
           c->may_alias||c->packed||c->pack||!checked_type(c->type)||ClassOf(c->type)!=c||
           c->type->target!=target_model::Target::Linux||c->type->cv||
           (c->destructor&&!c->destructor->trivial))return false;
        if(!category) {
            const auto& ctor=static_cast<const SpecialMemberDecl&>(*w->members[0]);
            return tiny_constructor(c,&ctor,ctor.specifiers.size==1?TinyKind::Zero:TinyKind::Tag);
        }
        tiny_.category=c;
        if(!ordering_declaration(c,w->members[0],0)||!tiny_constructor(c,w->members[1],TinyKind::Category)||
           !w->members[2]||w->members[2]->kind!=DeclKind::Access)return false;
        for(unsigned j=0;j<4;++j)if(!ordering_declaration(c,w->members[3+j],j+1))return false;
        for(unsigned j=0;j<13;++j)if(!ordering_friend(w->members[7+j],j))return false;
        return true;
    }
    bool tiny_argument(const Expr* e,uint64_t bits,bool category) {
        if(!e||!e->facts||!step(e->location)||e->facts->entity||!int32(e->facts->type)||
           e->facts->category!=ValueCategory::PRValue)return false;
        const auto* x=e->facts->conversion;
        if(!pair_standard(x)||!x->initialization||x->argument||x->constructor||x->first!=LvalueTransform::None||
           x->second!=(category?ValueConversion::IntegralConversion:ValueConversion::None)||
           !(category?ordering_byte(x->target):int32(x->target))||!same_type(x->target,x->result))return false;
        if(bits==UINT64_MAX) {
            if(e->kind!=ExprKind::Unary||e->facts->flags)return false;
            const auto& minus=static_cast<const UnaryExpr&>(*e);
            if(minus.op!=TokenKind::OP_MINUS||minus.alternative)return false;
            e=minus.operand;
            if(!e||!e->facts||!int32(e->facts->type)||e->facts->entity||
               e->facts->category!=ValueCategory::PRValue||!pair_conversion(e,LvalueTransform::None,false))
                return false;
            bits=1;
        }
        if(e->kind!=ExprKind::Literal||e->facts->value!=bits||
           e->facts->flags!=(bits?0:kNullLiteral))return false;
        const auto& lit=static_cast<const LiteralExpr&>(*e);
        return !lit.has_string_value&&!lit.imaginary&&!lit.bit_int&&!lit.floating;
    }
    bool tiny_variable(const SimpleDecl& d,const Scope* owner) {
        if((!tiny_.category&&tiny_.tags.empty())||!tag_mode(owner)||d.decomposition||d.attributes||
           d.declarators.size!=1||d.specifiers.size!=3||!search_word(d.specifiers[0],TokenKind::KW_INLINE)||
           !search_word(d.specifiers[1],TokenKind::KW_CONSTEXPR)||d.specifiers[2].kind!=DeclSpecKind::Name)
            return false;
        const auto& i=d.declarators[0];
        const auto* q=i.declarator;
        const auto* b=i.declared;
        const auto* init=i.initializer;
        if(!b||!b->entity||b->entity->kind!=EntityKind::Variable||b->kind!=BindingKind::Variable||
           !binding_identity(b)||b->introduced_by_using||b->hidden||b->invisible||
           !q||q->nested||q->attributes||q->abstract||!q->suffixes.empty()||!q->pointers.empty()||
           q->pack!=PackPosition::None||q->c_prototype_star||q->c_nested_type_attributes||
           !q->name||q->name->global||q->name->typename_keyword||q->name->dependent_qualifier||
           !init||init->kind!=InitializerKind::Braced||!init->arguments.empty()||init->array_copy||
           init->parenthesized_aggregate||init->array_element||!init->expression||
           init->expression->kind!=ExprKind::BracedInit)return false;
        const auto* v=static_cast<const VariableEntity*>(b->entity);
        if(v->name!=b->name||b->declared_in!=v->owner||!checked_type(v->type)||
           v->type->kind!=TypeKind::Class||v->type->cv!=kConst||!v->defined||!v->is_inline||
           !v->is_constexpr||v->is_extern||v->is_thread_local||v->internal_linkage||v->c_linkage||v->member||
           v->templ||v->is_mutable||v->is_constinit||v->constant!=ConstantState::Object||!v->constructor||
           v->initializer_pending||v->throwing_initializer||v->alignment_request||v->asm_gpr||
           graph_.symbol_attributes(v)||graph_.asm_label(v)||
           graph_.object_alias_index.find(v)!=PointerMap::kMissing)return false;
        const auto* c=ClassOf(v->type);
        if(!c||c->owner!=owner||!expected_param_name(d.specifiers[2].name,c->name))return false;
        const bool category=c==tiny_.category;
        if(v->is_static!=category||v->owner!=(category?c->scope:owner)||
           q->name->components.size!=(category?2u:1u)||q->name->last().identifier!=b->name)return false;
        for(const auto& word:q->name->components)
            if(word.kind!=NameComponentKind::Identifier||word.has_arguments||word.template_keyword)return false;
        const auto* slot=graph_.names.find(v->owner,v->name);
        if(!slot||slot->value!=b||slot->type||slot->functions||slot->tag)return false;
        uint64_t bits=0;
        if(category) {
            if(tiny_.definitions>=4||q->name->components[0].identifier!=c->name||
               tiny_.values[tiny_.definitions]!=v||v->constructor!=tiny_.category_ctor)return false;
            bits=tiny_.definitions==0?UINT64_MAX:tiny_.definitions==3?1:0;
        }else {
            const auto hit=tiny_.tags.find(c);
            if(hit==tiny_.tags.end()||v->constructor!=hit->second||tiny_.defined.contains(c))return false;
        }
        const auto& list=static_cast<const BracedInitList&>(*init->expression);
        if(!list.facts||list.elements.size!=1||list.trailing_comma||list.has_c_designators||list.designators||
           !list.c_designators.empty()||list.union_member||list.result_source||
           !tiny_argument(list.elements[0],bits,category))return false;
        const auto* value=analyzer_.evaluated_value(v);
        uint64_t size=0,alignment=0;
        if(!value||value->kind!=ValueKind::Class||value->extra||value->count!=unsigned(category)||
           !same_type(value->type,c->type)||!analyzer_.object_layout(c->type,size,alignment)||
           size!=1||alignment!=1)return false;
        if(category) {
            if(!value->elements||value->elements[0].kind!=ValueKind::Integer||c->members->offset||
               !ordering_byte(value->elements[0].type)||value->elements[0].bits!=bits)return false;
            ++tiny_.definitions;
            out_.ordering_values.push_back({v,bits});
        }else {
            tiny_.defined.insert(c);
            tiny_.tags_to_emit.push_back(v);
        }
        ++out_.constant_value_checks;
        ++out_.lookup_identity_checks;
        return true;
    }
    bool complete_tiny_objects() {
        if(tiny_.bodies.empty())return !tiny_.category&&!tiny_.zero&&tiny_.tags.empty();
        if(bool(tiny_.zero)!=bool(tiny_.category)||tiny_.defined.size()!=tiny_.tags.size()||
           tiny_.definitions!=(tiny_.category?4u:0u)||tiny_.copies.size()!=(tiny_.category?2u:0u)||
           tiny_.bodies.size()!=tiny_.tags.size()+(tiny_.category?17u:0u)||tiny_.bodies.size()>4096)return false;
        const auto* uses=analyzer_.native_function_uses();
        if(!uses||uses->size()>budget_)return false;
        budget_-=uses->size();
        std::unordered_map<const FunctionEntity*,unsigned> count;
        std::unordered_set<const FunctionEntity*> returned;
        bool string_copy=false;
        for(const auto& edge:*uses) {
            if(!tiny_.bodies.contains(edge.target)) {
                if(tiny_.bodies.contains(edge.caller))return false;
                continue;
            }
            if(!edge.call||!edge.target->constructor)return false;
            ++count[edge.target];
            // The return of the checked three-way string comparison binds
            // the existing const category copy. Keep the full ODR count
            // and require both original friend callers independently.
            if(edge.caller&&edge.caller==string_operators_.roots[StringOperators::ThreeWay]) {
                if(!string_operators_.finished||string_copy||!string_operator_observed(edge)||
                   edge.expression||!tiny_.category||edge.target->owner!=tiny_.category->scope||
                   !edge.target->implicit||!edge.target->trivial)return false;
                string_copy=true;
                continue;
            }
            if(edge.caller) {
                const auto copy=tiny_.copies.find(edge.caller);
                if(copy==tiny_.copies.end()||copy->second!=edge.target||!returned.insert(edge.caller).second)
                    return false;
            }else if(edge.target!=tiny_.category_ctor) {
                const auto* owner=edge.target->owner;
                if(!owner||!owner->entity||owner->entity->kind!=EntityKind::Class)return false;
                const auto found=tiny_.tags.find(static_cast<const ClassEntity*>(owner->entity));
                if(found==tiny_.tags.end()||found->second!=edge.target)return false;
            }
        }
        if(string_copy!=bool(string_operators_.roots[StringOperators::ThreeWay])||
           returned.size()!=tiny_.copies.size()||count[tiny_.category_ctor]!=tiny_.definitions)return false;
        for(const auto& [cls,ctor]:tiny_.tags)if(count[ctor]!=1)return false;
        for(const auto* f:tiny_.bodies) {
            if(!step(UINT32_MAX)||!f||f->odr_use_observations==UINT8_MAX||
               f->odr_use_observations!=count[f]||f->used||f->explicit_instantiation)return false;
            out_.constant_object_bodies.push_back(f);
        }
        out_.inline_tags.insert(out_.inline_tags.end(),tiny_.tags_to_emit.begin(),tiny_.tags_to_emit.end());
        return true;
    }
