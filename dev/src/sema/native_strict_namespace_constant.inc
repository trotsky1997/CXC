// SPDX-License-Identifier: Apache-2.0
// Only value reads of these constant definitions are in scope. Their
// emitted read-only objects require a separate physical witness.
    std::unordered_set<const Entity*> namespace_constants_;
    bool namespace_constant(const SimpleDecl& d,const InitDeclarator& i,const Scope* owner) {
        const auto* b=i.declared;
        const auto* init=i.initializer;
        if(summaries_||!owner||owner->kind!=ScopeKind::Namespace||d.attributes||d.decomposition||
           !b||b->kind!=BindingKind::Variable||b->declared_in!=owner||!binding_identity(b)||
           !b->entity||b->entity->kind!=EntityKind::Variable||b->introduced_by_using||b->hidden||b->invisible||
           !i.declarator||!plain_name(i.declarator->name)||i.declarator->name->global||
           i.declarator->name->components.size!=1||i.declarator->name->last().identifier!=b->name||
           !init||init->kind!=InitializerKind::Assign||!init->expression)return false;
        const auto* v=static_cast<const VariableEntity*>(b->entity);
        const auto* slot=graph_.names.find(owner,b->name);
        if(!slot||slot->value!=b||v->name!=b->name||v->owner!=owner||!v->defined||v->is_extern||v->is_static||
           v->member||v->templ||v->is_thread_local||v->c_linkage||!v->is_inline||!v->is_constexpr||
           v->constant!=ConstantState::Value||v->constructor||v->throwing_initializer||v->initializer_pending||
           v->alignment_request||v->asm_gpr||graph_.asm_label(v)||graph_.symbol_attributes(v)||
           graph_.object_alias_index.find(v)!=PointerMap::kMissing||!checked_type(v->type)||v->type->cv!=kConst||
           (!int32(v->type->unqualified)&&!uint32(v->type->unqualified))||
           !value_identity(v->value.type,v->type))return false;
        int64_t number=0;
        const auto* value=bare(init->expression);
        if(!literal_number(value,number)||!converted_to(value,v->type)||!value_identity(value->facts->type,v->type)||
           (value->facts->flags&(kUserLiteral|kOperatorCall|kDependentUse|kValueDependentUse|kUserConverted))||
           !scalar_constant(v->value.type,v->value.bits)||uint32_t(number)!=uint32_t(v->value.bits)||
           !namespace_constants_.insert(v).second)return false;
        out_.value_only_constants.push_back(v);
        ++out_.constant_value_checks;
        return true;
    }
    bool constant_read(const Expr* e,const Entity* entity) {
        const auto* c=e->facts->conversion;
        if(e->facts->category!=ValueCategory::LValue||!same_type(entity->type,e->facts->type)||
           !c||c->form!=ConversionForm::Standard||c->constructor||c->first!=LvalueTransform::LvalueToRvalue||
           c->second!=ValueConversion::None||!value_identity(c->result,entity->type))return false;
        ++out_.lookup_identity_checks;
        return true;
    }
    // Independently compare the nonnegative value operands of ABI
    // assertions. Stay within the typed, folded, built-in integer domain.
    bool abi_constant_term(const Scope* owner,const Expr* term,uint64_t& value) {
        const auto* e=bare(term);
        if(!e||!step(e->location)||!plain_prvalue(e)||!checked_type(e->facts->type)||
           (e->facts->flags&(kRuntimeSize|kRuntimeSizeOperand|kUserLiteral|kUserConverted|kValueDependentUse|
                            kDependentUse|kSpecializationQuery)))return false;
        const auto* c=e->facts->conversion;
        if(c&&(c->form!=ConversionForm::Standard||c->constructor||c->first!=LvalueTransform::None||
               (c->second!=ValueConversion::None&&c->second!=ValueConversion::IntegralConversion)||
               (!int32(c->result)&&!wide_unsigned(c->result))))return false;
        value=e->facts->value;
        if(e->kind==ExprKind::Literal) {
            const auto& l=static_cast<const LiteralExpr&>(*e);
            return !l.floating&&!l.imaginary&&!l.bit_int&&!l.has_string_value&&int32(e->facts->type)&&value<=2147483647u;
        }
        if(!pair_records_.empty()&&wide_unsigned(e->facts->type)) {
            const TypeId* id=nullptr;
            const bool alignment=e->kind==ExprKind::TypeTrait;
            if(alignment) {
                const auto& t=static_cast<const TypeTraitExpr&>(*e);
                if(t.keyword!=TokenKind::KW_ALIGNOF||t.c_standard_alignof||t.operand)return false;
                id=t.type;
            } else if(e->kind==ExprKind::Sizeof) {
                const auto& s=static_cast<const SizeofExpr&>(*e);
                if(!s.operand)id=s.type;
            }
            if(id&&!id->declarator&&id->specifiers.size==1&&id->specifiers[0].kind==DeclSpecKind::Name) {
                const auto* n=id->specifiers[0].name;
                if(!plain_name(n)||n->global||n->components.size!=1)return false;
                const auto* slot=graph_.names.find(owner,n->last().identifier);
                const auto* b=slot?slot->type:nullptr;
                if(!b||slot->value||b->declared_in!=owner||b->introduced_by_using||b->hidden||b->invisible||
                   b->aligned_alias||!binding_identity(b)||!pair_record(b->type)||
                   (b->kind!=BindingKind::TypeAlias&&b->kind!=BindingKind::Type))return false;
                uint64_t size=0,align=0;
                return analyzer_.object_layout(b->type,size,align)&&size==16&&align==8&&value==(alignment?align:size);
            }
        }
        if(e->kind!=ExprKind::Sizeof||!wide_unsigned(e->facts->type))return false;
        const auto& s=static_cast<const SizeofExpr&>(*e);
        if(!s.type||s.operand||s.type->declarator)return false;
        const auto specs=s.type->specifiers;
        if(!specs.size||specs.size>2||specs[0].kind!=DeclSpecKind::Keyword)return false;
        FundamentalType builtin;
        if(specs.size==2) {
            if(specs[0].keyword!=TokenKind::KW_LONG||specs[1].kind!=DeclSpecKind::Keyword)return false;
            if(specs[1].keyword==TokenKind::KW_LONG)builtin=FundamentalType::LongLongInt;
            else if(specs[1].keyword==TokenKind::KW_DOUBLE)builtin=FundamentalType::LongDouble;
            else return false;
        } else switch(specs[0].keyword) {
        case TokenKind::KW_CHAR:builtin=FundamentalType::Char;break;
        case TokenKind::KW_SHORT:builtin=FundamentalType::ShortInt;break;
        case TokenKind::KW_INT:builtin=FundamentalType::Int;break;
        case TokenKind::KW_LONG:builtin=FundamentalType::LongInt;break;
        case TokenKind::KW_FLOAT:builtin=FundamentalType::Float;break;
        case TokenKind::KW_DOUBLE:builtin=FundamentalType::Double;break;
        default:return false;
        }
        return value==FundamentalTypeSize(builtin,target_model::Target::Linux);
    }
    bool abi_constant_assertion(const StaticAssertDecl& d,const Scope* owner) {
        if(summaries_||!owner||owner->kind!=ScopeKind::Namespace||d.user_defined_message||!d.condition)return false;
        std::vector<const Expr*> pending{d.condition};
        unsigned terms=0;
        while(!pending.empty()) {
            const auto* e=bare(pending.back());pending.pop_back();
            if(!e||!step(e->location)||!plain_prvalue(e)||e->kind!=ExprKind::Binary||
               !checked_type(e->facts->type)||!scalar(e->facts->type)||
               e->facts->type->fundamental!=FundamentalType::Bool||++terms>127)return false;
            const auto& b=static_cast<const BinaryExpr&>(*e);
            if(b.op==TokenKind::OP_LAND) {
                pending.push_back(b.left);pending.push_back(b.right);continue;
            }
            uint64_t a=0,z=0;
            if(b.op!=TokenKind::OP_EQ||!abi_constant_term(owner,b.left,a)||!abi_constant_term(owner,b.right,z)||a!=z)return false;
        }
        ++out_.constant_value_checks;
        return true;
    }
