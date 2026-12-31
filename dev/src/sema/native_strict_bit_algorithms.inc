// SPDX-License-Identifier: Apache-2.0
// Check an implicit-int scoped enumeration with either a final alias
// or a contiguous series. Neither is enrolled in the byte ABI domain.
    bool constant_choice(const EnumDecl& d,const Scope* owner) {
        const auto* s=d.enum_specifier;
        const bool style=s&&s->enumerators.size==5&&expansion_.primary&&
            expansion_.primary->owner==owner&&rounding_.length&&!rounding_.style;
        if(!tag_mode(owner)||!s||!s->scoped||s->underlying||!s->has_body||s->attributes||
           !plain_name(s->name)||s->name->qualified()||(!style&&s->enumerators.size!=3))return false;
        const auto* key=s->name->last().identifier;
        const auto* e=graph_.names.find(owner,key);
        const auto* b=e?e->tag:nullptr;
        if(!b||e->type!=b||e->value||e->functions||b->kind!=BindingKind::Type||!binding_identity(b)||
           !b->scoped||b->name!=key||b->declared_in!=owner||b->hidden||b->invisible||b->introduced_by_using||
           !b->entity||b->entity->kind!=EntityKind::Enum)return false;
        const auto* en=static_cast<const EnumEntity*>(b->entity);
        uint64_t size=0,align=0;
        if(en->definition!=s||!en->defined||!en->scoped||!en->fixed||en->negative||en->definition_active||
           en->owner!=owner||en->name!=key||!en->scope||en->scope->entity!=en||en->scope->parent!=owner||
           en->templ||!checked_type(en->type)||en->type->kind!=TypeKind::Enum||en->type->entity!=en||
           en->type->cv||!int32(en->underlying)||en->underlying->cv||!checked_type(en->underlying)||
           en->underlying->target!=target_model::Target::Linux||!analyzer_.object_layout(en->type,size,align)||
           size!=4||align!=4)return false;
        const auto* actual=en->scope->bindings;
        const EnumeratorEntity* choices[2]{};
        for(unsigned i=0;i<s->enumerators.size;++i) {
            const auto& w=s->enumerators[i];
            if(!w.name||(style?bool(w.value):!w.value||!w.value->facts)||!step(w.location))return false;
            const auto* slot=graph_.names.find(en->scope,w.name);
            const auto* v=slot?slot->value:nullptr;
            if(!v||v!=actual||v->kind!=BindingKind::Enumerator||v->declaration!=b||v->name!=w.name||
               v->declared_in!=en->scope||!binding_identity(v)||!v->entity||v->entity->kind!=EntityKind::Enumerator)
                return false;
            const auto* ev=static_cast<const EnumeratorEntity*>(v->entity);
            const auto* f=w.value?w.value->facts:nullptr;
            if(ev->owner!=en->scope||ev->enumeration!=en||ev->name!=w.name||ev->argument||
               ev->value_dependent||ev->extended_value||!same_type(ev->type,en->type)||
               !same_type(ev->value.type,en->type)||(f&&(!same_type(f->type,en->underlying)||f->conversion)))return false;
            if(style) {
                if(ev->value.bits!=i)return false;
            }else if(i<2) {
                uint64_t bits=0;
                if(f->flags||!literal_int32(w.value,bits)||bits!=ev->value.bits||
                   (i&&choices[0]->value.bits==bits))return false;
                choices[i]=ev;
            }else {
                const auto* other=choices[unsigned(f->entity==choices[1])];
                if(f->flags!=kFolded||f->entity!=other||ev->value.bits!=other->value.bits||
                   !expected_param_name(expected_id(w.value),other->name))return false;
            }
            actual=actual->next;
        }
        if(actual||!inert_int_enums_.insert(en).second)return false;
        ++out_.enum_declaration_checks;
        out_.enum_enumerator_checks+=s->enumerators.size;
        if(style)rounding_.style=en;
        return true;
    }

    // A dependent disjunction with the five distinct unsigned integer
    // types. The predicate and its consumers must remain unselected.
    struct BitPatterns {
        const ConceptEntity* predicate=nullptr;
        const FunctionEntity* left=nullptr;
        const FunctionEntity* width=nullptr;
        const FunctionEntity* cast=nullptr;
        unsigned seen=0;
    } bits_;
    bool bit_unsigned(const TypeId* t,unsigned kind) {
        if(!t||!selector_empty_declarator(t->declarator)||
           t->specifiers.size!=(kind==2?1u:kind==4?3u:2u)||!search_word(t->specifiers[0],TokenKind::KW_UNSIGNED))return false;
        return kind==2||(search_word(t->specifiers[1],kind?kind==1?TokenKind::KW_SHORT:TokenKind::KW_LONG:TokenKind::KW_CHAR)&&
                         (kind!=4||search_word(t->specifiers[2],TokenKind::KW_LONG)));
    }
    bool bit_predicate(const ConceptEntity* c,const Scope* owner,const Identifier* id) {
        if(!c||c->owner!=owner||c->name!=id||!c->head||!c->head->ordinal||c->head->count!=1||c->head->trailing_pack!=1||
           !isolated_at(owner,c->head->ordinal)||bits_.predicate)return false;
        const auto* expr=c->definition;
        const ClassEntity* same=nullptr;
        for(unsigned i=5;i--;) {
            const auto* part=i?expected_binary(expr,TokenKind::OP_LOR):nullptr;
            if(i&&!part)return false;
            const auto* n=expected_id(i?part->right:expr);
            if(!n||n->components.size!=4||!invoke_component(n->components[2],2)||
               !invoke_component(n->last(),0))return false;
            const auto point=c->head->ordinal;
            const auto* parent=invoke_namespace(graph_.global,n->components[0],point);
            const auto* ns=parent?invoke_namespace(parent,n->components[1],point):nullptr;
            if(!ns||!element_namespace(c->parameters,n,ns,2,2,point))return false;
            const auto& key=n->components[2];
            const auto* entry=graph_.names.find(ns,key.identifier);
            const auto* b=entry?entry->tag:nullptr;
            if(!b||b!=entry->type||entry->value||!IsClassTemplate(b)||!b->entity||
               b->entity->kind!=EntityKind::Class||b->introduced_by_using||b->declared_in!=ns||
               !b->ordinal||b->ordinal>point)return false;
            const auto* cls=static_cast<const ClassEntity*>(b->entity);
            const auto it=same_type_patterns_.find(cls);
            if(!invoke_tag(cls,ns,key)||it==same_type_patterns_.end()||!it->second.partial||
               (same&&same!=cls)||n->last().identifier!=predicate_value_name(cls)||
               !selector_written_type_arg(key.arguments[0],c->head->parameters[0]->name)||
               key.arguments[1].pack||key.arguments[1].expression||!bit_unsigned(key.arguments[1].type,i))return false;
            same=cls;
            if(i)expr=part->left;
        }
        return true;
    }
    bool bit_head(const TemplateDecl& td,const FunctionEntity* f,const TemplateHead* h,const ConstraintPredicate* guard) {
        if(!guard||guard->head!=h||guard->parameters!=f->template_parameters||guard->definition||guard->trailing||
           guard->prototype||guard->this_type||guard->normalized||guard->normalization_state!=FactState::NotStarted||
           guard->type_constraint_count!=1||!guard->type_constraints||guard->type_constraints[0].index||
           f->template_parameters->directives||!h->ordinal||!isolated_at(f->owner,h->ordinal))return false;
        const auto* p=h->parameters[0];
        const auto* w=td.parameters->parameters[0];
        const auto* n=guard->type_constraints[0].name;
        if(!w||w->kind!=TemplateParameterKind::ConstrainedType||w->specifiers.size!=1||w->default_type||
           w->specifiers[0].kind!=DeclSpecKind::Name||w->specifiers[0].name!=n||w->pack||!w->name||
           w->default_value||w->declarator||w->parameters||!plain_name(n)||n->qualified()||
           !p||p->owner!=f->template_parameters||p->name!=w->name||p->index||p->non_type||p->pack||
           p->template_template||!p->canonical||p->canonical->canonical!=p->canonical||
           !checked_type(p->type)||p->type->kind!=TypeKind::TemplateParameter||p->type->cv||
           !same_type(p->type,p->canonical->type)||(h->defaults&&h->defaults[0])||
           (h->default_values&&h->default_values[0]))return false;
        const auto* e=graph_.names.find(p->owner,p->name);
        const auto* id=n->last().identifier;
        if(!e||!e->type||e->type->entity!=p||e->type->declared_in!=p->owner||!same_type(e->type->type,p->type)||
           graph_.names.find(p->owner,id))return false;
        const auto* c=local_concept(f->owner,id);
        if(!c||c->location>=td.location)return false;
        if(bits_.predicate)return bits_.predicate==c;
        if(!bit_predicate(c,f->owner,id)||!concepts_.identities.insert(c).second)return false;
        bits_.predicate=c;
        return true;
    }

    bool bit_size(const Expr* e,const Identifier* name) {
        e=bare(e);
        if(!e||e->kind!=ExprKind::Sizeof)return false;
        const auto& s=static_cast<const SizeofExpr&>(*e);
        return s.type?!s.operand&&expected_param_name(transform_name(s.type),name):
               s.parenthesized&&expected_param_name(expected_id(s.operand),name);
    }
    bool bit_builtin(const Expr* e,const Identifier* name,const Identifier* value=nullptr) {
        e=bare(e);
        if(!e||e->kind!=ExprKind::BuiltinTrait)return false;
        const auto& x=static_cast<const BuiltinTraitExpr&>(*e);
        return x.trait==(value?GnuTrait::BitCast:GnuTrait::IsTriviallyCopyable)&&x.types.size==1&&
            expected_param_name(transform_name(x.types[0]),name)&&
            (value?expected_param_name(expected_id(x.operand),value):!x.operand);
    }
    bool bit_cast_guard(const TemplateDecl& t,const FunctionEntity* f,const TemplateHead* h,
                        const ConstraintPredicate* g) {
        if(!g||!TemplateConstraint(t)||g->head!=h||g->parameters!=f->template_parameters||
           g->owner!=f->owner||g->definition!=TemplateConstraint(t)||g->this_type||g->trailing||
           g->type_constraint_count||g->prototype||g->normalized||g->normalization_state!=FactState::NotStarted)
            return false;
        for(unsigned i=0;i<2;++i)
            if(!selector_type_head(t.parameters->parameters[i],h->parameters[i],f->template_parameters,i,false,
                h->defaults?h->defaults[i]:nullptr,h->default_values?h->default_values[i]:nullptr)||
               h->parameters[i]->owner!=f->template_parameters)return false;
        const auto* to=h->parameters[0]->name;
        const auto* from=h->parameters[1]->name;
        const auto* last=expected_binary(g->definition,TokenKind::OP_LAND);
        const auto* first=last?expected_binary(last->left,TokenKind::OP_LAND):nullptr;
        const auto* eq=first?expected_binary(first->left,TokenKind::OP_EQ):nullptr;
        return eq&&bit_size(eq->left,to)&&bit_size(eq->right,from)&&bit_builtin(first->right,to)&&
            bit_builtin(last->right,from);
    }
    static const Expr* bit_op(const Expr* e,TokenKind op) {
        e=bare(e);
        if(!e||e->kind!=ExprKind::Unary)return nullptr;
        const auto& x=static_cast<const UnaryExpr&>(*e);
        return x.op==op&&!x.alternative?x.operand:nullptr;
    }
    static const CastExpr* bit_cast_expr(const Expr* e) {
        e=bare(e);
        return e&&e->kind==ExprKind::Cast&&static_cast<const CastExpr*>(e)->cast==TokenKind::KW_STATIC_CAST?
               static_cast<const CastExpr*>(e):nullptr;
    }
    bool bit_id(const Expr* e,const Binding* b) {
        return b&&b->name&&expected_param_name(expected_id(e),b->name);
    }
    static const Expr* bit_stmt(const Stmt* s) {
        if(!s||s->kind!=StmtKind::Expression)return nullptr;
        const auto& x=static_cast<const ExpressionStmt&>(*s);
        return x.contract_assertion?nullptr:x.expression;
    }
    // Only automatic, uniquely bound locals with an assignment initializer.
    enum class BitLocal { Counter, Width, Shift, Extended };
    const Expr* bit_local(const Scope* block,const Stmt* s,const Binding* b,BitLocal role) {
        if(!s||s->kind!=StmtKind::Declaration||!b||!b->name||b->declared_in!=block||
           b->kind!=BindingKind::Variable||!b->entity||b->entity->kind!=EntityKind::Variable||
           b->entity->owner!=block||b->entity->name!=b->name||!automatic(b->entity)||
           !same_type(b->type,b->entity->type)||graph_.names.find(block->parent,b->name))return nullptr;
        const auto* slot=graph_.names.find(block,b->name);
        const auto* decl=static_cast<const DeclarationStmt*>(s)->declaration;
        if(!slot||slot->value!=b||slot->type||!decl||decl->kind!=DeclKind::Simple)return nullptr;
        const auto& d=static_cast<const SimpleDecl&>(*decl);
        const auto& w=d.specifiers;
        const bool local=role==BitLocal::Counter;
        if(d.attributes||d.decomposition||d.declarators.size!=1||w.size!=(local?1u:2u)||
           (!local&&!search_word(w[0],role==BitLocal::Width?TokenKind::KW_CONSTEXPR:TokenKind::KW_CONST))||
           !search_word(w[w.size-1],role==BitLocal::Extended?TokenKind::KW_AUTO:TokenKind::KW_INT)||
           (role==BitLocal::Extended?!b->dependent:!int32(b->type))||b->type->cv!=(local?0:kConst))return nullptr;
        const auto& x=d.declarators[0];
        const auto* init=x.initializer;
        return x.declared==b&&probe_name(x.declarator,b,block,false)&&init&&init->kind==InitializerKind::Assign&&
            !init->array_copy&&init->arguments.empty()?init->expression:nullptr;
    }

    bool bit_count_loop(const CompoundItems& body,const Scope* block,const Identifier* t,const Binding* input,
                        bool& width) {
        using K=TokenKind;
        const auto* counter=block->bindings;
        if(body.size!=3||!counter||counter->next||
           !expected_literal(bit_local(block,body[0],counter,BitLocal::Counter),"0")||
           !body[1]||body[1]->kind!=StmtKind::While||!bit_id(inert_return(body[2]),counter))return false;
        const auto& loop=static_cast<const ConditionalLoopStmt&>(*body[1]);
        if(loop.condition.declaration||!loop.body||loop.body->kind!=StmtKind::Compound)return false;
        const auto& stmts=static_cast<const CompoundStmt&>(*loop.body).items;
        width=bit_id(loop.condition.expression,input);
        const auto* ne=expected_binary(loop.condition.expression,K::OP_NE);
        if(stmts.size!=2||(!width&&(!ne||!bit_id(ne->left,input)||!expected_literal(ne->right,"0")))||
           !bit_id(bit_op(bit_stmt(stmts[width?0:1]),K::OP_INC),counter))return false;
        const auto* assign=expected_binary(bit_stmt(stmts[width?1:0]),K::OP_ASS,ExprKind::Assign);
        if(!assign||!bit_id(assign->left,input))return false;
        const auto* cast=bit_cast_expr(assign->right);
        if(!cast||!expected_param_name(transform_name(cast->type),t))return false;
        const auto* op=expected_binary(cast->operand,width?K::OP_RSHIFT:K::OP_AMP);
        if(!op||!bit_id(op->left,input))return false;
        if(width)return expected_literal(op->right,"1");
        const auto* minus=expected_binary(op->right,K::OP_MINUS);
        return minus&&bit_id(minus->left,input)&&expected_literal(minus->right,"1");
    }
    bool bit_extent(const Expr* e,const Identifier* t) {
        const auto* mul=expected_binary(e,TokenKind::OP_STAR);
        return mul&&bit_size(mul->left,t)&&expected_literal(mul->right,"8");
    }
    bool bit_left(const CompoundItems& body,const Scope* block,const Identifier* t,const Binding* input) {
        using K=TokenKind;
        const auto* width=block->bindings;
        const auto* shift=width?width->next:nullptr;
        const auto* value=shift?shift->next:nullptr;
        if(body.size!=5||!value||value->next||!bit_extent(bit_local(block,body[0],width,BitLocal::Width),t))return false;
        const auto* mod=expected_binary(bit_local(block,body[1],shift,BitLocal::Shift),K::OP_MOD);
        const auto* sum=mod?expected_binary(mod->left,K::OP_PLUS):nullptr;
        const auto* normalized=sum?expected_binary(sum->left,K::OP_MOD):nullptr;
        if(!normalized||!bit_id(normalized->left,input->next)||!bit_id(normalized->right,width)||
           !bit_id(sum->right,width)||!bit_id(mod->right,width)||!body[2]||body[2]->kind!=StmtKind::If)return false;
        const auto& test=static_cast<const IfStmt&>(*body[2]);
        if(test.condition.declaration||test.else_branch||test.is_constexpr||test.consteval_kind!=IfStmt::Consteval::None||
           !bit_id(bit_op(test.condition.expression,K::OP_LNOT),shift)||!bit_id(inert_return(test.then_branch),input))
            return false;
        const auto* extend=bit_cast_expr(bit_local(block,body[3],value,BitLocal::Extended));
        if(!extend||!bit_unsigned(extend->type,4)||!bit_id(extend->operand,input))return false;
        const auto* cast=bit_cast_expr(inert_return(body[4]));
        if(!cast||!expected_param_name(transform_name(cast->type),t))return false;
        const auto* combine=expected_binary(cast->operand,K::OP_BOR);
        const auto* lhs=combine?expected_binary(combine->left,K::OP_LSHIFT):nullptr;
        const auto* rhs=combine?expected_binary(combine->right,K::OP_RSHIFT):nullptr;
        const auto* rem=rhs?expected_binary(rhs->right,K::OP_MINUS):nullptr;
        return lhs&&rem&&bit_id(lhs->left,value)&&bit_id(lhs->right,shift)&&bit_id(rhs->left,value)&&
            bit_id(rem->left,width)&&bit_id(rem->right,shift);
    }
    bool bit_right(const Expr* e,const Scope* scope,const Identifier* t,const Binding* input,uint32_t point) {
        const auto* left=bits_.left;
        if(!left||!e||e->kind!=ExprKind::Call||e->facts)return false;
        const auto& call=static_cast<const CallExpr&>(*e);
        const auto* n=expected_id(call.callee);
        if(call.arguments.size!=2||!bit_id(call.arguments[0],input)||!plain_name(n)||n->components.size!=2||
           n->global||n->last().identifier!=left->name||!point||!left->definition_ordinal||
           left->definition_ordinal>=point||!element_namespace(scope,n,left->owner,1,1,point))return false;
        const auto* mod=expected_binary(bit_op(call.arguments[1],TokenKind::OP_MINUS),TokenKind::OP_MOD);
        const auto* c=mod?bit_cast_expr(mod->right):nullptr;
        return c&&bit_id(mod->left,input->next)&&c->type&&selector_empty_declarator(c->type->declarator)&&
            c->type->specifiers.size==1&&search_word(c->type->specifiers[0],TokenKind::KW_INT)&&bit_extent(c->operand,t);
    }

    bool bit_function(const TemplateDecl& td,const FunctionDecl& d,const FunctionEntity* f,const TemplateHead* h) {
        const auto* t=f->type;
        const auto* block=f->scope->children;
        const auto* slot=graph_.names.find(f->owner,f->name);
        const ConstraintPredicate* g=nullptr;
        if(!step(d.location)||!slot||slot->type||slot->value!=d.declared||!slot->functions||slot->functions->next||
           slot->functions->binding!=d.declared||!f->nothrow||!f->exception_spec||f->default_arguments||
           f->noexcept_pending||f->is_operator||f->contracts||!block||block->kind!=ScopeKind::Block||
           block->parent!=f->scope||block->directives||block->next_sibling||!checked_type(t)||
           t->kind!=TypeKind::Function||t->function_cv||t->variadic||!same_type(t,f->signature)||!t->params||
           !NativeStrictTemplateAudit::constraint(analyzer_,f,g)||d.attributes||d.specifiers.size!=2||
           !search_word(d.specifiers[0],TokenKind::KW_CONSTEXPR)||!probe_name(d.declarator,d.declared,f->owner,true)||
           f->body!=&d.body||d.body.try_block||d.body.reserved_call||d.body.ctor_initializer||!d.body.body)return false;
        const bool cast=h->count==2;
        if(cast?!bit_cast_guard(td,f,h,g):!bit_head(td,f,h,g))return false;
        const auto* param=h->parameters[0];
        const auto* params=f->parameters;
        const auto& suffix=d.declarator->suffixes[0];
        if(!params||params->parameters.size!=t->param_count||params->has_defaults||params->ellipsis||
           suffix.kind!=DeclaratorSuffixKind::Function||suffix.parameters!=params||suffix.qualifiers.size!=1||
           suffix.qualifiers[0].kind!=FunctionQualifierKind::Noexcept||suffix.qualifiers[0].has_operand||
           suffix.qualifiers[0].noexcept_operand||t->param_count<1||t->param_count>(cast?1u:2u))return false;
        const bool count=!cast&&t->param_count==1;
        if(count?(!int32(t->element)||t->element->cv||!search_word(d.specifiers[1],TokenKind::KW_INT)):
           (!same_type(t->element,param->type)||d.specifiers[1].kind!=DeclSpecKind::Name||
            !expected_param_name(d.specifiers[1].name,param->name)))return false;
        const auto* input=f->scope->bindings;
        const auto* b=input;
        for(unsigned i=0;i<t->param_count;++i) {
            const auto* a=params->parameters[i];
            const auto* arg=t->params[i];
            if(!b||!b->name||!a||a->default_argument||a->explicit_object||
               !exchange_parameter(f->scope,b,b->name,arg)||a->specifiers.size!=(cast?2u:1u)||!arg||arg->cv)return false;
            if(cast) {
                const auto* src=h->parameters[1];
                if(!cast_reference_declarator(a->declarator,TokenKind::OP_AMP,false,false)||
                   !expected_param_name(a->declarator->name,b->name)||arg->kind!=TypeKind::LValueReference||
                   !arg->element||arg->element->cv!=kConst||!same_type(arg->element->unqualified,src->type)||
                   !search_word(a->specifiers[0],TokenKind::KW_CONST)||a->specifiers[1].kind!=DeclSpecKind::Name||
                   !expected_param_name(a->specifiers[1].name,src->name))return false;
            }else if(!probe_name(a->declarator,b,f->scope,false)||
                    (i?(!int32(arg)||!search_word(a->specifiers[0],TokenKind::KW_INT)):
                     (!same_type(arg,param->type)||a->specifiers[0].kind!=DeclSpecKind::Name||
                      !expected_param_name(a->specifiers[0].name,param->name))))return false;
            b=b->next;
        }
        if(b)return false;
        const auto& body=d.body.body->items;
        unsigned role=0;
        if(cast) {
            if(body.size!=1||block->bindings||block->children||
               !bit_builtin(inert_return(body[0]),param->name,input->name))return false;
            role=16;
        }else if(count) {
            bool width=false;
            if(!bit_count_loop(body,block,param->name,input,width))return false;
            role=width?8:4;
        }else if(body.size==1) {
            if(block->bindings||block->children||!bit_right(inert_return(body[0]),block,param->name,input,f->definition_ordinal))return false;
            role=2;
        }else {
            if(!bit_left(body,block,param->name,input))return false;
            role=1;
        }
        if((bits_.seen&role)||!inert_functions_.emplace(f,InertPattern{InertRole::BitAlgorithm,nullptr}).second)return false;
        if(role==1)bits_.left=f;
        if(role==8)bits_.width=f;
        if(role==16)bits_.cast=f;
        bits_.seen|=role;
        ++out_.lookup_identity_checks;
        return true;
    }
