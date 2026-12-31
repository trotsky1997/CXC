// SPDX-License-Identifier: Apache-2.0
// A forward class template with explicit, closed arithmetic specializations.
// Forming a scalar constant does not justify reading its storage. A
// demanded int, unsigned or bool function must re-enter the existing
// checked-body, call-edge, ABI and machine path.
    std::unordered_map<const ClassEntity*,unsigned> numeric_primaries_;
    std::unordered_set<const ClassEntity*> numeric_specializations_;
    std::unordered_set<const VariableEntity*> numeric_constants_;
    std::unordered_set<const FunctionEntity*> numeric_methods_;

    std::unordered_map<const ClassEntity*,unsigned> numeric_projections_;
    // A pure positional alias such as alias<T> = Family<T> introduces
    // no new class. Reconcile all hits on the canonical dependent key
    // and reject demands through either the alias or the primary.
    bool numeric_projection(const TemplateDecl& t,const Scope* owner,const AliasDecl& d) {
        const auto* b=d.declared;
        if(numeric_primaries_.empty()||!d.name||d.attributes||!b||b->name!=d.name||!b->ordinal||
           b->kind!=BindingKind::TypeAlias||!b->entity||b->entity->kind!=EntityKind::AliasTemplate||
           b->introduced_by_using||!b->hidden||b->invisible||b->aligned_alias||b->declared_in!=owner||
           b->entity->owner!=owner||!isolated_at(owner,b->ordinal)||!same_type(b->type,b->entity->type)||
           b->type->kind!=TypeKind::Class||b->type->cv)return false;
        const auto* entry=graph_.names.find(owner,d.name);
        const auto* alias=static_cast<const AliasTemplateEntity*>(b->entity);
        const auto* h=alias->head;
        const auto* p=h&&h->parameters&&h->count==1?h->parameters[0]:nullptr;
        if(!p||!entry||entry->type!=b||entry->tag||entry->value||alias->discarded||h->alias_requests||
           !probe_head(t,h,p->owner,owner))return false;
        const auto* c=ClassOf(b->type);
        const auto* f=c?c->templ:nullptr;
        if(!f||!f->pattern||!numeric_primaries_.contains(f->pattern)||!f->dependent||
           f->role!=TemplateRole::Specialization||f->argument_count!=1||!f->arguments||
           !same_type(f->arguments[0],p->type)||f->definition||f->definition_parameters||f->partial||
           f->definition_state!=FactState::NotStarted||f->explicit_instantiation||f->extern_instantiation||
           f->explicit_specialization||f->alias_stand_in||c->complete||c->scope||c->members||
           c->layout!=FactState::NotStarted||c->name!=f->pattern->name||c->owner!=f->pattern->owner||
           !same_type(c->type,b->type))return false;
        const auto* n=transform_name(d.type);
        if(!n||n->global||n->dependent_qualifier||n->typename_keyword||n->components.empty()||
           !isolated_at(c->owner,h->ordinal)||!sequence_id(n->last(),f->pattern,1)||
           !selector_written_type_arg(n->last().arguments[0],p->name))return false;
        if(n->components.size==1) {
            if(c->owner!=owner||!element_lookup(p->owner,owner,c->name,n->location,h->ordinal))return false;
        }else if(!element_namespace(p->owner,n,c->owner,1,1,h->ordinal))return false;
        const auto* e=graph_.names.find(c->owner,c->name);
        const auto* tag=e?e->type:nullptr;
        if(!tag||tag!=e->tag||e->value||!IsClassTemplate(tag)||tag->introduced_by_using||
           tag->entity!=f->pattern||tag->declared_in!=c->owner||!tag->ordinal||tag->ordinal>=h->ordinal)return false;
        auto it=numeric_projections_.find(c);
        if(it==numeric_projections_.end()) {
            if(f->specialization_location!=n->last().location)return false;
            numeric_projections_.emplace(c,0);
        }else {
            if(it->second>=UINT8_MAX-1)return false;
            ++it->second;
        }
        ++out_.lookup_identity_checks;
        return true;
    }
    bool numeric_template(const TemplateDecl& t,const Scope* owner) {
        if(summaries_||allocation_role_||!owner||owner->kind!=ScopeKind::Namespace||
           t.kind!=DeclKind::Template||!t.declaration||
           !t.parameters||TemplateConstraint(t))return false;
        if(t.declaration->kind==DeclKind::Alias)
            return numeric_projection(t,owner,static_cast<const AliasDecl&>(*t.declaration));
        if(t.declaration->kind!=DeclKind::Class)return false;
        const auto& spec=static_cast<const ClassDecl&>(*t.declaration).specifier;
        const auto* written=spec.kind==DeclSpecKind::Class?spec.class_specifier:nullptr;
        const auto* name=written?written->name:spec.kind==DeclSpecKind::Elaborated?spec.name:nullptr;
        if(!name||name->global||name->dependent_qualifier||name->components.size!=1||
           name->last().kind!=NameComponentKind::Identifier||!name->last().identifier)return false;
        const auto* entry=graph_.names.find(owner,name->last().identifier);
        const auto* tag=entry?entry->tag:nullptr;
        if(!tag||tag->kind!=BindingKind::Type||tag->declared_in!=owner||!tag->entity||
           tag->entity->kind!=EntityKind::Class||tag->introduced_by_using||tag->hidden||tag->invisible)return false;
        const auto* primary=static_cast<const ClassEntity*>(tag->entity);
        const auto* f=primary->templ;
        if(!f||f->role!=TemplateRole::Template||!f->head||f->head->count!=1||!f->head->parameters||
           !f->head->parameters[0]||f->partials||f->partial_positions||f->definition||primary->complete||
           f->alias_stand_in||f->explicit_specialization||f->explicit_instantiation||f->extern_instantiation||
           primary->owner!=owner||primary->key!=TokenKind::KW_CLASS||primary->name!=tag->name||
           !same_type(tag->type,primary->type))return false;
        if(!written) {
            const auto* scope=f->head->parameters[0]->owner;
            return spec.keyword==TokenKind::KW_CLASS&&!name->last().has_arguments&&
                probe_head(t,f->head,scope,owner)&&numeric_primaries_.emplace(primary,0).second;
        }
        // A positional T in any later dependent use can also match an
        // opaque wrapper's own-argument key. Ownership is settled by the
        // first proved declaration, never by the mere existence of a key.
        auto provisional=element_steps_.find(primary);
        if(provisional!=element_steps_.end()) {
            const auto& s=provisional->second;
            if(s.role!=ElementRole::Wrapper||s.formation||s.alternate||s.remove_ref||s.member||s.projections||
               !isolated_at(owner,tag->ordinal)||!numeric_primaries_.emplace(primary,0).second)return false;
            element_steps_.erase(provisional);
        }else if(forwards_.transfer_numeric(primary)&&!numeric_primaries_.emplace(primary,0).second)return false;
        auto it=numeric_primaries_.find(primary);
        if(it==numeric_primaries_.end()||!t.parameters->parameters.empty()||!name->last().has_arguments||
           name->last().arguments.size!=1||name->last().arguments[0].pack||
           written->key!=primary->key||written->pack||written->attributes||written->final||written->has_base_clause||
           !written->bases.empty()||written->members.size<3||written->members.size>96)return false;
        if(!numeric_definition(*written,primary))return false;
        ++it->second;
        ++out_.numeric_trait_classes;
        return true;
    }
    bool numeric_definition(const ClassSpecifier& w,const ClassEntity* primary) {
        const ClassEntity* cls=nullptr;
        const Type* argument=nullptr;
        unsigned fields=0;
        std::unordered_set<const FunctionEntity*> methods;
        if(!w.members[0]||w.members[0]->kind!=DeclKind::Access||
           static_cast<const AccessDecl*>(w.members[0])->access!=TokenKind::KW_PUBLIC)return false;
        for(uint32_t j=1;j<w.members.size;++j) {
            const auto* m=w.members[j];
            if(!m||!step(m->location))return false;
            if(m->kind==DeclKind::Simple) {
                const auto& s=static_cast<const SimpleDecl&>(*m);
                if(s.attributes||s.decomposition||s.declarators.empty()||!methods.empty())return false;
                for(const auto& i:s.declarators) {
                    const auto* b=i.declared;
                    if(!step(m->location)||!b||b->kind!=BindingKind::Variable||!b->entity||
                       b->entity->kind!=EntityKind::Variable||!binding_identity(b)||b->access!=Access::Public||
                       !b->declared_in||b->declared_in->kind!=ScopeKind::Class||!b->declared_in->entity||
                       b->declared_in->entity->kind!=EntityKind::Class)return false;
                    if(!cls) {
                        cls=static_cast<const ClassEntity*>(b->declared_in->entity);
                        const auto* t=cls->templ;
                        if(!t||t->role!=TemplateRole::Specialization||t->dependent||!t->explicit_specialization||
                           t->explicit_instantiation||t->extern_instantiation||t->partial||t->alias_stand_in||
                           t->pattern!=primary||t->argument_count!=1||!t->arguments||!cls->complete||!cls->empty||
                           cls->members||cls->member_count||cls->bases||cls->base_count||cls->polymorphic||
                           cls->dynamic||cls->user_declared_constructor||cls->owner!=primary->owner||
                           cls->scope!=b->declared_in||!checked_type(cls->type)||cls->type->entity!=cls)return false;
                        argument=t->arguments[0];
                        if(!checked_type(argument)||argument->kind!=TypeKind::Fundamental||argument->cv||
                           argument->fundamental>FundamentalType::LongDouble)return false;
                    }
                    if(!numeric_constant(i,cls))return false;
                    ++fields;
                }
            } else if(m->kind==DeclKind::Function&&cls) {
                const auto& d=static_cast<const FunctionDecl&>(*m);
                if(!numeric_method(d,cls,argument,methods))return false;
            } else return false;
        }
        if(!fields||methods.empty()||!numeric_specializations_.insert(cls).second)return false;
        for(const auto* f:methods)
            if(!service_overloads(f,methods,w.location)||!numeric_methods_.insert(f).second)return false;
        if(scalar(argument)) {
            if(!static_scalar_classes_.insert(cls).second)return false;
            ++out_.static_member_class_checks;
            for(const auto* f:methods) {
                if(!f->definition_location||!static_scalar_members_.emplace(f,Definition{
                        f->body,f->definition_location-1}).second)return false;
                ++out_.static_member_declaration_checks;
            }
        }
        out_.numeric_trait_values+=fields;
        out_.numeric_trait_functions+=methods.size();
        return true;
    }
    bool numeric_constant(const InitDeclarator& i,const ClassEntity* cls) {
        const auto* b=i.declared;
        const auto* v=static_cast<const VariableEntity*>(b->entity);
        const auto* scope=cls->scope;
        if(!probe_name(i.declarator,b,scope,false)||v->owner!=scope||v->name!=b->name||
           !v->defined||!v->is_inline||!v->is_static||!v->is_constexpr||v->is_mutable||v->member||
           v->is_thread_local||v->alignment_request||v->constructor||v->throwing_initializer||
           v->initializer_pending||v->is_extern||v->templ||graph_.asm_label(v)||graph_.symbol_attributes(v)||
           graph_.object_alias_index.find(v)!=PointerMap::kMissing||
           !i.initializer||i.initializer->kind!=InitializerKind::Assign||!checked_type(v->type)||
           v->type->cv!=kConst||!scalar(v->type)||v->constant!=ConstantState::Value||
           !value_identity(v->type,v->value.type))return false;
        const auto* entry=graph_.names.find(scope,v->name);
        const auto* e=bare(i.initializer->expression);
        if(!entry||entry->value!=b||!e||!plain_prvalue(e)||!value_identity(e->facts->type,v->type)||
           !converted_to(e,v->type)||(e->facts->flags&(kUserLiteral|kUserConverted|kDependentUse|kValueDependentUse)))
            return false;
        if(v->type->fundamental==FundamentalType::Bool) {
            if(e->kind!=ExprKind::KeywordLiteral)return false;
            const auto k=static_cast<const KeywordLiteralExpr*>(e)->keyword;
            if((k!=TokenKind::KW_TRUE&&k!=TokenKind::KW_FALSE)||v->value.bits!=uint64_t(k==TokenKind::KW_TRUE))return false;
        } else {
            int64_t n=0;
            if(!literal_number(e,n)||uint32_t(n)!=uint32_t(v->value.bits))return false;
        }
        if(!numeric_constants_.insert(v).second)return false;
        out_.unmaterialized_constants.push_back(v);
        return true;
    }

    bool numeric_method(const FunctionDecl& d,const ClassEntity* cls,const Type* type,
                        std::unordered_set<const FunctionEntity*>& methods) {
        const auto* b=d.declared;
        const auto* f=function(b);
        if(!f||!b||b->access!=Access::Public||f->owner!=cls->scope||b->declared_in!=f->owner||
           b->introduced_by_using||b->hidden||b->invisible||!binding_identity(b)||!f->defined||!f->member||
           !f->is_static||!f->is_inline||!f->inline_member||!f->is_constexpr||!f->nothrow||f->noexcept_pending||
           f->is_consteval||f->templated||f->instantiated||f->is_virtual||f->deleted||f->defaulted||
           f->is_operator||f->explicit_object||f->implicit||f->default_arguments||f->unanalyzed_body||
           f->definition_demanded||!explicit_abi_supported(f)||!checked_type(f->type)||
           !f->body||f->body->body!=d.body.body||!d.body.body||d.body.body->items.size!=1||
           d.attributes||d.body.ctor_initializer||d.body.try_block||d.body.reserved_call)return false;
        const auto* sig=f->type->canonical;
        const auto* stmt=d.body.body->items[0];
        if(sig->kind!=TypeKind::Function||sig->function_cv||sig->variadic||sig->param_count||
           !same_type(sig->element,type)||!stmt||stmt->kind!=StmtKind::Return)return false;
        const auto* expr=bare(static_cast<const ValueStmt*>(stmt)->value);
        // The semantic demand_node is the last lexical reference, which
        // may be a call from another non-materialized member. Permit only
        // the one already-proved member edge. Roots are audited separately.
        if(!numeric_result(expr,type,methods))return false;
        if(f->demands) {
            const auto* x=expr;
            if(x->kind==ExprKind::Unary)x=bare(static_cast<const UnaryExpr*>(x)->operand);
            if(!x||x->kind!=ExprKind::Call||!x->facts||!(x->facts->flags&kDirectCall)||
               !f->demands->call||f->demands->next||f->demands!=f->last_demand||
               f->demands->function!=x->facts->entity)return false;
        }
        return methods.insert(f).second;
    }
    static bool numeric_literal(const Expr* e) {
        e=bare(e);
        if(!plain_prvalue(e)||(e->facts->flags&(kUserLiteral|kUserConverted|kDependentUse|kValueDependentUse)))return false;
        if(e->kind==ExprKind::KeywordLiteral) {
            const auto k=static_cast<const KeywordLiteralExpr*>(e)->keyword;
            return k==TokenKind::KW_TRUE||k==TokenKind::KW_FALSE;
        }
        if(e->kind!=ExprKind::Literal)return false;
        const auto& v=static_cast<const LiteralExpr&>(*e);
        return !v.bit_int&&!v.imaginary&&!v.has_string_value;
    }
    bool numeric_bound(const Expr* e) {
        e=bare(e);
        if(!e||!e->facts||!checked_type(e->facts->type)||e->facts->type->kind!=TypeKind::Fundamental||
           IsFloating(e->facts->type))return false;
        if(numeric_literal(e))return true;
        // The negative extreme is written as -MAX - 1, in a signed
        // fundamental type and without any user conversion or call.
        const auto* sub=expected_binary(e,TokenKind::OP_MINUS);
        if(!sub||!plain_prvalue(e)||!numeric_literal(sub->right)||sub->right->facts->value!=1)return false;
        const auto* neg=bare(sub->left);
        if(!plain_prvalue(neg)||neg->kind!=ExprKind::Unary)return false;
        const auto& u=static_cast<const UnaryExpr&>(*neg);
        if(u.op!=TokenKind::OP_MINUS||!numeric_literal(u.operand)||
           !same_type(neg->facts->type,e->facts->type)||!same_type(u.operand->facts->type,e->facts->type))return false;
        const auto* ty=e->facts->type;
        return ty->fundamental<=FundamentalType::LongLongInt&&
            (int32(ty)?u.operand->facts->value<=2147483647u:
             FundamentalTypeSize(ty->fundamental,ty->target)==8&&u.operand->facts->value<=uint64_t(INT64_MAX));
    }
    bool numeric_result(const Expr* e,const Type* type,const std::unordered_set<const FunctionEntity*>& methods) {
        if(!e||!e->facts||e->facts->category!=ValueCategory::PRValue||!same_type(e->facts->type,type)||
           (e->facts->flags&(kOperatorCall|kUserConverted|kUserLiteral|kVirtualCall)))return false;
        // The dependence bits survive name lookup inside the explicit
        // specialization. Only a concrete call to a preceding, checked
        // member (optionally negated) can discharge that use.
        const bool from_member=(e->facts->flags&(kDependentUse|kValueDependentUse))!=0;
        if(from_member&&e->kind!=ExprKind::Call&&e->kind!=ExprKind::Unary)return false;
        if(e->kind==ExprKind::Cast) {
            const auto& c=static_cast<const CastExpr&>(*e);
            return !IsFloating(type)&&c.cast==TokenKind::KW_STATIC_CAST&&plain_prvalue(e)&&numeric_bound(c.operand);
        }
        if(e->kind==ExprKind::Literal)return IsFloating(type)&&numeric_literal(e);
        if(e->kind==ExprKind::Unary&&IsFloating(type)&&plain_prvalue(e)) {
            const auto& u=static_cast<const UnaryExpr&>(*e);
            e=bare(u.operand);
            if(u.op!=TokenKind::OP_MINUS||!e||!e->facts||!same_type(e->facts->type,type))return false;
        }
        if(e->kind!=ExprKind::Call)return false;
        const auto& call=static_cast<const CallExpr&>(*e);
        if(!call.callee||call.callee->kind!=ExprKind::Id)return false;
        const auto* f=e->facts;
        if(f->flags&kIntrinsic) {
            if(from_member||f->entity||!IsFloating(type)||(f->flags&(kDependentUse|kValueDependentUse)))return false;
            if(f->value==uint64_t(Intrinsic::Inf))return call.arguments.empty();
            if(f->value!=uint64_t(Intrinsic::Nan)&&f->value!=uint64_t(Intrinsic::NanSignaling))return false;
            if(call.arguments.size!=1||!call.arguments[0]||call.arguments[0]->kind!=ExprKind::Literal)return false;
            const auto* l=static_cast<const LiteralExpr*>(call.arguments[0]);
            // An ordinary empty string literal is a one-element char
            // array. has_string_value marks a separate stored spelling.
            const auto* t=l->facts?l->facts->type:nullptr;
            return t&&t->kind==TypeKind::Array&&t->has_array_bound()&&t->bound==1&&checked_type(t)&&
                t->element&&t->element->kind==TypeKind::Fundamental&&t->element->fundamental==FundamentalType::Char&&
                !l->facts->entity&&!(l->facts->flags&(kUserConverted|kUserLiteral));
        }
        if(!(f->flags&kDirectCall)||!f->entity||f->entity->kind!=EntityKind::Function||!call.arguments.empty()||
           (f->flags&(kVirtualCall|kOperatorCall|kUserLiteral|kUserConverted)))return false;
        const auto* member=static_cast<const FunctionEntity*>(f->entity);
        return methods.contains(member)&&unqualified_id(call.callee,member->name)&&
            same_type(member->type->canonical->element,type)&&f->type->dependence!=2;
    }
    bool numeric_read(const Expr* e,const Entity* entity) {
        if(!entity||entity->kind!=EntityKind::Variable)return false;
        const auto* v=static_cast<const VariableEntity*>(entity);
        if(!numeric_constants_.contains(v)||!v->owner||!v->owner->entity||
           v->owner->entity->kind!=EntityKind::Class||
           !numeric_specializations_.contains(static_cast<const ClassEntity*>(v->owner->entity)))return false;
        const auto* f=e->facts;
        const auto* c=f->conversion;
        if(f->category!=ValueCategory::LValue||!(f->flags&kStaticConstant)||
           (f->flags&(kUserConverted|kOperatorCall))||f->value!=v->value.bits||!same_type(f->type,v->type)||
           !c||c->form!=ConversionForm::Standard||c->first!=LvalueTransform::LvalueToRvalue||
           c->second!=ValueConversion::None||c->constructor||c->argument||c->after||
           !value_identity(c->result,v->type))return false;
        ++out_.constant_value_checks;
        ++out_.lookup_identity_checks;
        return true;
    }
#include "sema/native_strict_decimal_numeric.inc"
    bool numeric_instance(const SpecializationKey& key,const Entity* e) {
        if(!key.primary||key.primary->kind!=EntityKind::Class||
           !numeric_primaries_.contains(static_cast<const ClassEntity*>(key.primary)))return true;
        if(!e||e->kind!=EntityKind::Class)return false;
        const auto* c=static_cast<const ClassEntity*>(e);
        if(!c->templ||c->templ->pattern!=key.primary||c->templ->argument_count!=1||key.count!=1||
           !key.arguments||!c->templ->arguments||!same_type(key.arguments[0],c->templ->arguments[0]))return false;
        if(numeric_specializations_.contains(c))return true;
        if(fp_numeric_form(key,c))return true;
        const auto i=numeric_projections_.find(c);
        if(i==numeric_projections_.end()||i->second!=c->templ->dependent_repeats)return false;
        numeric_projections_.erase(i);
        return true;
    }
    bool audit_numeric_traits() {
        if(numeric_primaries_.empty())return true;
        for(const auto& row:numeric_primaries_)if(!step(UINT32_MAX)||!row.second)return false;
        for(const auto* v:analyzer_.demanded_variables())
            if(!step(UINT32_MAX)||!v||numeric_constants_.contains(v))return false;
        for(const auto* c:analyzer_.explicit_class_instantiations())
            if(!step(UINT32_MAX)||!c||numeric_specializations_.contains(c)||
               (c->templ&&numeric_primaries_.contains(c->templ->pattern)))return false;
        return true;
    }
