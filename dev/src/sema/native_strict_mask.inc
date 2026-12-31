// SPDX-License-Identifier: Apache-2.0
// A private mask is defined by a constant unsigned shift, optionally
// followed by subtraction of one. Re-evaluate the source operands before
// comparing against the analyzer bits and the independently lowered data.
// The type and the width come from the semantic graph, never the spelling.
    std::unordered_set<const Entity*> private_masks_;

    static bool mask_word(const Type* t) {
        return t&&t->kind==TypeKind::Fundamental&&!t->cv&&t->target==target_model::Target::Linux&&
            (t->fundamental==FundamentalType::UnsignedLongInt||
             t->fundamental==FundamentalType::UnsignedLongLongInt)&&
            FundamentalTypeSize(t->fundamental,t->target)==8;
    }

    bool mask_node(const Expr* e,const Type* to,bool init) {
        if(!e||!step(e->location)||!plain_prvalue(e)||!checked_type(e->facts->type)||
           (e->facts->flags&~kNullLiteral)||e->facts->type->cv)return false;
        const auto* c=e->facts->conversion;
        if(!pair_standard(c)||c->initialization!=init||c->first!=LvalueTransform::None||
           c->constructor||c->argument||!same_type(c->target,to)||!c->result||
           !same_type(c->result->unqualified,to->unqualified))return false;
        return c->second==(same_type(to->unqualified,e->facts->type)?
                           ValueConversion::None:ValueConversion::IntegralConversion);
    }

    bool mask_literal(const Expr* e,const Type* to,uint64_t& bits) {
        if(!mask_node(e,to,false)||e->kind!=ExprKind::Literal)return false;
        const auto& l=static_cast<const LiteralExpr&>(*e);
        if(l.floating||l.imaginary||l.bit_int||l.has_string_value)return false;
        bits=e->facts->value;
        return int32(e->facts->type)?bits<=INT32_MAX:mask_word(e->facts->type);
    }

    bool mask_value(const Expr* root,const Type* target,uint64_t& bits) {
        if(!mask_node(root,target,true)||root->kind!=ExprKind::Binary||!mask_word(root->facts->type))
            return false;
        const auto* operation=static_cast<const BinaryExpr*>(root);
        const auto* word=root->facts->type;
        const bool subtract=operation->op==TokenKind::OP_MINUS;
        if(subtract) {
            uint64_t minus=0;
            if(!mask_literal(operation->right,word,minus)||minus!=1||
               !mask_node(operation->left,word,false)||operation->left->kind!=ExprKind::Paren)return false;
            const auto* inner=static_cast<const ParenExpr*>(operation->left)->inner;
            if(!mask_node(inner,word,false)||!same_type(inner->facts->type,word)||
               inner->kind!=ExprKind::Binary)return false;
            operation=static_cast<const BinaryExpr*>(inner);
        }
        if(operation->op!=TokenKind::OP_LSHIFT||!operation->left||!operation->left->facts||
           !same_type(operation->left->facts->type,word)||!operation->right||!operation->right->facts||
           !int32(operation->right->facts->type))return false;
        uint64_t left=0,count=0;
        if(!mask_literal(operation->right,operation->right->facts->type,count)||count>=64)return false;
        if(operation->left->kind==ExprKind::FunctionalCast) {
            if(!mask_node(operation->left,word,false))return false;
            const auto& cast=static_cast<const FunctionalCastExpr&>(*operation->left);
            if(cast.compound_type||cast.list()||cast.type.size!=1||cast.type[0].kind!=DeclSpecKind::Name||
               cast.arguments.size!=1||!mask_literal(cast.arguments[0],word,left))return false;
        } else if(!mask_literal(operation->left,word,left))return false;
        if(!left||left>(UINT64_MAX>>count))return false;
        bits=(left<<count)-uint64_t(subtract);
        return true;
    }

    bool private_mask(const SimpleDecl& d,const InitDeclarator& i) {
        const auto* b=i.declared;
        if(summaries_||d.attributes||d.decomposition||d.declarators.size!=1||!b||
           b->kind!=BindingKind::Variable||!b->entity||b->entity->kind!=EntityKind::Variable||
           !binding_identity(b)||b->hidden||b->invisible||b->introduced_by_using||
           !i.declarator||!plain_name(i.declarator->name)||i.declarator->name->global||
           i.declarator->name->components.size!=1||i.declarator->name->last().identifier!=b->name||
           !i.initializer||i.initializer->kind!=InitializerKind::Assign)return false;
        const auto* v=static_cast<const VariableEntity*>(b->entity);
        const auto* home=b->declared_in;
        if(!home||home->kind!=ScopeKind::Namespace||!home->entity||home->entity->kind!=EntityKind::Namespace||
           home->entity->name||!home->parent||v->owner!=home||v->name!=b->name)return false;
        const auto* space=static_cast<const NamespaceEntity*>(home->entity);
        const auto* slot=graph_.names.find(home,v->name);
        if(space->scope!=home||space->owner!=home->parent||!space->depth||!space->internal||
           !slot||slot->value!=b||!v->defined||!v->internal_linkage||v->is_inline||v->is_constexpr||
           v->is_extern||v->is_static||v->c_linkage||v->is_thread_local||v->member||v->templ||
           v->constructor||v->throwing_initializer||v->initializer_pending||v->constant!=ConstantState::Value||
           v->alignment_request||v->asm_gpr||graph_.asm_label(v)||graph_.symbol_attributes(v)||
           graph_.object_alias_index.find(v)!=PointerMap::kMissing||!checked_type(v->type)||
           v->type->cv!=kConst||!wide_unsigned(v->type)||!value_identity(v->value.type,v->type))return false;
        uint64_t bits=0;
        if(!mask_value(i.initializer->expression,v->type,bits)||bits!=v->value.bits||
           !private_masks_.insert(v).second)return false;
        ++out_.constant_value_checks;
        out_.value_only_constants.push_back(v);
        return true;
    }
