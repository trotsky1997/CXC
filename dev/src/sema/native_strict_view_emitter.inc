// SPDX-License-Identifier: Apache-2.0
// Two aggregate records feed an undemanded const formatter. The witness
// closes over one view sink and the previously checked padding template.
// This is not an execution proof for the mantissa or exponent arithmetic.
    enum class EmitSlot {
        Text,Count,Point, Mantissa,Exponent,Places,Mark,Special,Alternate,Negative,
        Split,Actual,Leading,Start,Span,Buffer,Cursor,Magnitude, Total
    };
    struct EmitFrame {
        const VariableEntity* fields[unsigned(EmitSlot::Total)]{};
        const FunctionEntity* fn=nullptr;
        const FunctionEntity* sink=nullptr;
        const FunctionEntity* pad=nullptr;
        const Entity* out=nullptr;
        const Scope* scope=nullptr;
        const VariableEntity* get(EmitSlot field) const {return fields[unsigned(field)];}
    };
    struct EmitShape {
        EmitFrame declarations;
        const ClassEntity* digits=nullptr;
        const ClassEntity* record=nullptr;
        const FunctionEntity* pattern=nullptr;
        const FunctionEntity* block=nullptr;
    } emit_;
    ViewSet emit_instances_;
    bool emission_complete() const {
        return !emit_.digits||(emit_.record&&emit_.pattern&&emit_.block&&
                             (!emit_instances_.empty()||formatting_.primary));
    }
    static bool emit_keyword(const Expr* e,TokenKind keyword) {
        return e&&e->kind==ExprKind::KeywordLiteral&&static_cast<const KeywordLiteralExpr*>(e)->keyword==keyword;
    }
    bool emit_array(const Declarator* d,const VariableEntity* v,bool fixed) {
        if(!v||!v->name||!iterator_name(d,true)||!expected_param_name(d->name,v->name)||
           !checked_type(v->type)||v->type->kind!=TypeKind::Array||v->type->runtime_array()||
           v->type->c_variably_modified||!search_type(v->type->element,SearchType::PlainChar)||
           v->type->bound<1||v->type->bound>16384||(fixed&&v->type->bound!=6))return false;
        const auto& s=d->suffixes[0];
        if(s.kind!=DeclaratorSuffixKind::Array||s.array_cv||s.array_static||s.array_star||
           !s.bound||s.bound->kind!=ExprKind::Literal)return false;
        if(s.bound->facts) {
            if(s.bound->facts->entity||s.bound->facts->value!=v->type->bound)return false;
        } else if(!fixed||!expected_literal(s.bound,"6"))return false;
        const auto& lit=static_cast<const LiteralExpr&>(*s.bound);
        return !lit.bit_int&&!lit.floating&&!lit.imaginary&&!lit.has_string_value;
    }
    bool emit_field_type(const DeclSpecifier& s,const Type* t,const Scope* owner,EmitSlot field) {
        using S=EmitSlot;
        using K=TokenKind;
        if(!checked_type(t)||t->cv)return false;
        switch(field) {
        case S::Text:case S::Buffer:return search_word(s,K::KW_CHAR);
        case S::Mark:return search_word(s,K::KW_CHAR)&&search_type(t,SearchType::PlainChar);
        case S::Mantissa:
            if(formatting_.primary)return formatter_mantissa(s,t);
            return emit_.digits&&view_named(s,emit_.digits->name)&&same_type(t,emit_.digits->type);
        case S::Special:case S::Alternate:case S::Negative:
            return search_word(s,K::KW_BOOL)&&search_type(t,SearchType::Bool);
        case S::Count:case S::Point:case S::Exponent:case S::Split:case S::Actual:case S::Start:case S::Magnitude:
            return search_word(s,K::KW_INT)&&search_type(t,SearchType::Int);
        case S::Places:case S::Leading:case S::Span:case S::Cursor:
            return writer_type(owner,s,true)&&same_type(t,views_.width);
        default:return false;
        }
    }
    bool emit_initial(const Initializer* init,EmitSlot field) {
        using S=EmitSlot;
        if(field==S::Mantissa)return !init;
        if(!init||!init->arguments.empty()||!init->expression||init->array_copy||init->array_element||
           init->parenthesized_aggregate)return false;
        const auto* e=init->expression;
        if(field==S::Text) {
            if(init->kind!=InitializerKind::Braced||e->kind!=ExprKind::BracedInit)return false;
            const auto& list=static_cast<const BracedInitList&>(*e);
            return !list.trailing_comma&&!list.has_c_designators&&!list.designators&&list.c_designators.empty()&&
                list.elements.size==1&&expected_literal(list.elements[0],"'0'");
        }
        if(init->kind!=InitializerKind::Assign)return false;
        if(field==S::Special||field==S::Alternate||field==S::Negative)return emit_keyword(e,TokenKind::KW_FALSE);
        return expected_literal(e,field==S::Point||field==S::Count?"1":"0");
    }
    bool emit_fields(EmitFrame& frame,const ClassEntity* cls,const ClassSpecifier& w,bool outer) {
        if(cls->member_count!=(outer?7u:3u)||!cls->members_initialized)return false;
        const auto* member=cls->members;
        unsigned ordinal=0;
        const unsigned fields=outer?5u:w.members.size;
        if(w.members.size<fields)return false;
        for(unsigned i=0;i<fields;++i) {
            const auto* d=w.members[i];
            if(!d||d->kind!=DeclKind::Simple||!step(d->location))return false;
            const auto& s=static_cast<const SimpleDecl&>(*d);
            if(s.decomposition||s.attributes||s.specifiers.size!=1||s.declarators.empty())return false;
            for(const auto& x:s.declarators) {
                if(!member||ordinal>=cls->member_count||member->packed||member->overlapping||member->bit_field||
                   member->ordinal!=ordinal||member->access!=Access::Public)return false;
                const auto slot=static_cast<EmitSlot>(ordinal+(outer?3:0));
                const auto* b=x.declared;
                const auto* v=member->variable&&member->variable->kind==EntityKind::Variable?
                    static_cast<const VariableEntity*>(member->variable):nullptr;
                if(!b||!v||!v->name||b->entity!=v||b->kind!=BindingKind::Variable||b->access!=Access::Public||
                   b->name!=v->name||b->declared_in!=cls->scope||!binding_identity(b)||b->hidden||b->invisible||
                   b->introduced_by_using||v->owner!=cls->scope||v->data_member!=member||!v->member||
                   v->is_static||v->is_mutable||v->is_extern||v->alignment_request||v->constructor||
                   v->is_thread_local||v->bit_field||!same_type(v->type,b->type)||
                   !emit_field_type(s.specifiers[0],v->type,cls->owner,slot)||!emit_initial(x.initializer,slot))return false;
                if(slot==EmitSlot::Text?!emit_array(x.declarator,v,false):
                   !probe_name(x.declarator,b,cls->scope,false))return false;
                frame.fields[unsigned(slot)]=v;
                ++out_.lookup_identity_checks;
                ++ordinal;
                member=member->next;
            }
        }
        return !member&&ordinal==cls->member_count;
    }
    bool emit_record(const ClassDecl& decl,const Scope* owner) {
        using K=TokenKind;
        const bool outer=emit_.digits!=nullptr;
        const auto* w=decl.specifier.kind==DeclSpecKind::Class?decl.specifier.class_specifier:nullptr;
        if(!w||writers_.empty()||emit_.record||!owner||owner->kind!=ScopeKind::Namespace||owner->directives||
           w->key!=K::KW_STRUCT||w->attributes||w->storage||w->final||w->pack||w->has_base_clause||
           !w->bases.empty()||!plain_name(w->name)||w->name->qualified()||w->members.size!=(outer?6u:2u)||
           (outer&&owner!=emit_.digits->owner))return false;
        const auto* n=graph_.names.find(owner,w->name->last().identifier);
        const auto* b=n?n->tag:nullptr;
        const auto* c=b&&b->entity&&b->entity->kind==EntityKind::Class?static_cast<const ClassEntity*>(b->entity):nullptr;
        if(!c||n->type!=b||n->value||b->kind!=BindingKind::Type||b->declared_in!=owner||!binding_identity(b)||
           !isolated_at(owner,b->ordinal)||b->hidden||b->invisible||b->introduced_by_using||b->dependent||
           c->name!=b->name||c->name!=w->name->last().identifier||
           !c->scope||c->scope->entity!=c||c->scope->directives||!c->complete||c->owner!=owner||
           c->scope->kind!=ScopeKind::Class||c->scope->parent!=owner||c->storage||c->inherits_constructors||
           c->key!=K::KW_STRUCT||c->anonymous||c->templ||c->is_final||c->packed||c->pack||
           c->may_alias||c->alignment_request||c->dynamic||c->polymorphic||c->user_declared_constructor||
           c->declared_copy_kinds||c->has_conversion_functions||c->base_count||c->bases||c->dependent_bases||
           !checked_type(c->type)||c->type->kind!=TypeKind::Class||ClassOf(c->type)!=c||c->type->cv||
           c->type->target!=target_model::Target::Linux||c->type->transparent_union())
            return false;
        for(const auto* f:{c->copy_constructor,c->move_constructor,c->copy_assignment,c->move_assignment,c->destructor})
            if(f&&(f->owner!=c->scope||!f->implicit||f->used||f->odr_use_observations||f->definition_demanded||
                   f->deleted||f->demand_node||f->demands))return false;
        EmitFrame fields=emit_.declarations;
        if(!emit_fields(fields,c,*w,outer))return false;
        if(!outer) {
            emit_.digits=c;
            emit_.declarations=fields;
            return true;
        }
        return emit_pattern(fields,c,owner,w->members[5]);
    }
    bool emit_pattern(EmitFrame& fields,const ClassEntity* c,const Scope* owner,const Decl* m) {
        using K=TokenKind;
        if(!m||m->kind!=DeclKind::Template)return false;
        const auto& t=static_cast<const TemplateDecl&>(*m);
        if(!t.declaration||t.declaration->kind!=DeclKind::Function)return false;
        const auto& d=static_cast<const FunctionDecl&>(*t.declaration);
        const auto* f=function(d.declared);
        if(!f||!probe_name(d.declarator,d.declared,c->scope,true)||d.attributes||d.specifiers.size!=2||
           !binding_identity(d.declared)||d.declared->hidden||d.declared->invisible||d.declared->introduced_by_using||
           !search_word(d.specifiers[0],K::KW_CONSTEXPR)||!search_word(d.specifiers[1],K::KW_VOID)||
           !f->templated||!f->templ||!probe_head(t,HeadOf(f),f->template_parameters,c->scope)||
           f->templ->trailing_result||f->templ->definition_type||f->instantiated||f->primary||
           f->definition_demanded||f->odr_use_observations||f->demand_node||f->demands||f->last_demand||
           f->definition_location!=d.location+1||f->body!=&d.body||f->owner!=c->scope||
           !f->scope||f->scope->parent!=f->template_parameters||f->constraint_predicate||
           f->instantiation!=FactState::NotStarted||PatternOf(f)||ArgumentsOf(f))return false;
        const auto* slot=graph_.names.find(c->scope,f->name);
        const auto& suffix=d.declarator->suffixes[0];
        const auto* args=f->parameters;
        if(!args||args->has_defaults||args->ellipsis||args->parameters.size!=1||
           suffix.kind!=DeclaratorSuffixKind::Function||suffix.parameters!=args||suffix.qualifiers.size!=1||
           suffix.qualifiers[0].kind!=FunctionQualifierKind::Cv||suffix.qualifiers[0].token!=K::KW_CONST||
           !slot||slot->value!=d.declared||!slot->functions||slot->functions->binding!=d.declared||
           slot->functions->next)return false;
        const auto* x=args->parameters[0];
        const auto* p=HeadOf(f)->parameters[0];
        if(!x||x->explicit_object||x->default_argument||x->specifiers.size!=1||!view_named(x->specifiers[0],p->name)||
           !cast_reference_declarator(x->declarator,K::OP_AMP,false,false))return false;
        fields.scope=owner;
        fields.fn=f;
        EmitFrame work=fields;
        if(!emit_body(work)||!expected_param_name(x->declarator->name,work.out->name)||
           !same_type(f->type->params[0]->element,p->type)||!work.pad)return false;
        emit_.declarations=fields;
        emit_.record=c;
        emit_.pattern=f;
        emit_.block=work.pad;
        return true;
    }
    // Independent walks of the template and its instantiated clone use
    // the same ordered roles. All data references must resolve to that
    // frame, including shadowing of a nested member by a local variable.
    bool emit_node(const EmitFrame& a,const Expr* e,ExprKind kind) {
        if(!e||e->kind!=kind||e->adl_only||e->explicit_c_extension||!step(e->location)||
           bool(e->facts)!=bool(a.sink))return false;
        if(!a.sink)return true;
        const auto* x=e->facts;
        const auto* c=x->conversion;
        const uint32_t origin=formatting_.primary?kDependentUse|kValueDependentUse:0;
        return checked_type(x->type)&&!x->entity&&!(x->flags&~(uint32_t(kNullLiteral|kImplicit)|origin))&&
            (!c||(c->form==ConversionForm::Standard&&!c->after&&!c->argument&&!c->constructor&&!c->ambiguous));
    }
    const BinaryExpr* emit_binary(const EmitFrame& a,const Expr* e,TokenKind op,bool assignment=false) {
        const auto kind=assignment?ExprKind::Assign:ExprKind::Binary;
        if(!emit_node(a,e,kind))return nullptr;
        const auto* x=static_cast<const BinaryExpr*>(e);
        return x->op==op&&!x->alternative?x:nullptr;
    }
    bool emit_value(const EmitFrame& a,const Expr* e,std::string_view text) {
        return emit_node(a,e,ExprKind::Literal)&&expected_literal(e,text);
    }
    bool emit_ref(const EmitFrame& a,const Expr* e,EmitSlot key) {
        const auto* v=a.get(key);
        if(!v||!e||e->adl_only||e->explicit_c_extension||!step(e->location))return false;
        if(e->facts) {
            const auto* cv=e->facts->conversion;
            if(e->facts->entity!=v||e->facts->category!=ValueCategory::LValue||
               !checked_type(e->facts->type)||
               (cv&&(cv->form!=ConversionForm::Standard||cv->after||cv->argument||cv->constructor||cv->ambiguous)))
                return false;
            const auto* t=e->facts->type;
            if(key==EmitSlot::Text) {
                if(t->kind!=TypeKind::Array||t->bound!=v->type->bound||t->runtime_array()||
                   !search_type(t->element,SearchType::Char))return false;
            } else if(!same_type(t->unqualified,v->type->unqualified))return false;
        }
        if(key>=EmitSlot::Mantissa)return writer_id(e,v,a.sink!=nullptr);
        if(e->kind!=ExprKind::Member||bool(e->facts)!=bool(a.sink))return false;
        const auto& part=static_cast<const MemberExpr&>(*e);
        return part.op==TokenKind::OP_DOT&&expected_param_name(part.member,v->name)&&
            writer_id(part.base,a.get(EmitSlot::Mantissa),a.sink!=nullptr);
    }
    bool emit_pair(const EmitFrame& a,const Expr* e,TokenKind op,EmitSlot l,EmitSlot r) {
        const auto* expr=emit_binary(a,e,op);
        return expr&&emit_ref(a,expr->left,l)&&emit_ref(a,expr->right,r);
    }
    bool emit_test(const EmitFrame& a,const Expr* e,TokenKind op,EmitSlot l,std::string_view val="0") {
        const auto* expr=emit_binary(a,e,op);
        return expr&&emit_ref(a,expr->left,l)&&emit_value(a,expr->right,val);
    }
    const Expr* emit_cast(const EmitFrame& a,const Expr* e,bool size=true) {
        if(!emit_node(a,e,ExprKind::FunctionalCast))return nullptr;
        const auto& x=static_cast<const FunctionalCastExpr&>(*e);
        if(x.type.size!=1||x.compound_type||x.aggregate||x.compound_storage||x.compound_static||
           x.compound_static_copy||x.braced||x.arguments.size!=1||
           (size?!writer_type(a.scope,x.type[0],true):!search_word(x.type[0],TokenKind::KW_CHAR)))return nullptr;
        return x.arguments[0];
    }
    bool emit_buffer_size(const EmitFrame& a,const Expr* e) {
        if(!emit_node(a,e,ExprKind::Sizeof))return false;
        const auto& sz=static_cast<const SizeofExpr&>(*e);
        return !sz.type&&emit_ref(a,bare(sz.operand),EmitSlot::Buffer);
    }
    bool emit_local(EmitFrame& a,const Stmt* s,EmitSlot key,const Expr*& initial) {
        const auto* d=iterator_declaration(s,DeclKind::Simple);
        if(!d||s->selection_init)return false;
        const auto& decl=static_cast<const SimpleDecl&>(*d);
        if(decl.attributes||decl.decomposition||decl.declarators.size!=1||decl.specifiers.size!=1)return false;
        const auto& x=decl.declarators[0];
        const auto* b=x.declared;
        const auto* v=b&&b->entity&&b->entity->kind==EntityKind::Variable?static_cast<const VariableEntity*>(b->entity):nullptr;
        if(!v||!v->name||v->name==a.out->name||b->kind!=BindingKind::Variable||b->name!=v->name||
           b->hidden||b->invisible||b->introduced_by_using||v->owner!=b->declared_in||!v->owner||
           v->owner->kind!=ScopeKind::Block||!enclosing_scope(a.fn->scope,v->owner)||
           !same_type(b->type,v->type)||v->is_extern||v->is_static||v->is_thread_local||v->is_mutable||
           v->is_constexpr||v->alignment_request||v->member||v->constructor||v->c_scope_cleanup||v->structured_binding||
           !emit_field_type(decl.specifiers[0],v->type,a.scope,key))return false;
        const auto* named=graph_.names.find(v->owner,v->name);
        if(!named||named->value!=b)return false;
        for(unsigned i=unsigned(EmitSlot::Mantissa);i<unsigned(EmitSlot::Total);++i)
            if(a.fields[i]&&v->name==a.fields[i]->name)return false;
        a.fields[unsigned(key)]=v;
        if(key==EmitSlot::Buffer)return !x.initializer&&emit_array(x.declarator,v,true);
        if(!probe_name(x.declarator,b,v->owner,false)||!x.initializer||x.initializer->kind!=InitializerKind::Assign||
           !x.initializer->arguments.empty()||!x.initializer->expression)return false;
        initial=x.initializer->expression;
        return true;
    }
    static const IfStmt* emit_branch(const Stmt* s,bool alternate=false) {
        if(!s||s->kind!=StmtKind::If||s->selection_init)return nullptr;
        const auto& b=static_cast<const IfStmt&>(*s);
        return !b.condition.declaration&&!b.is_constexpr&&!b.constexpr_value&&
            b.consteval_kind==IfStmt::Consteval::None&&b.then_branch&&bool(b.else_branch)==alternate?&b:nullptr;
    }
    const Expr* emit_pad(EmitFrame& a,const Stmt* s) {
        const auto* e=search_expr(s);
        const auto* fn=a.sink?writer_selected(e):nullptr;
        const auto* call=writer_call(e,2,fn);
        if(!call||bool(a.sink)!=bool(fn)||!writer_id(call->arguments[0],a.out,a.sink!=nullptr))return nullptr;
        const auto* name=expected_id(call->callee);
        const auto* item=name&&plain_name(name)&&!name->qualified()?graph_.names.find(a.scope,name->last().identifier):nullptr;
        const auto* primary=item&&item->functions&&!item->functions->next?function(item->functions->binding):nullptr;
        if(!primary||!writers_.contains(primary)||primary->owner!=a.scope||
           !unqualified_id(call->callee,primary->name)||!element_lookup(a.fn->scope,a.scope,primary->name,e->location,0))
            return nullptr;
        if(fn&&(fn->primary!=primary||primary!=emit_.block||call->callee->facts->entity!=fn))return nullptr;
        const auto* target=fn?fn:primary;
        if(a.pad&&a.pad!=target)return nullptr;
        a.pad=target;
        return call->arguments[1];
    }
    bool emit_send(const EmitFrame& a,const Stmt* s,unsigned index) {
        using S=EmitSlot;
        using K=TokenKind;
        const auto* call=writer_call(search_expr(s),1,a.sink);
        if(!call||!writer_id(call->callee,a.out,a.sink!=nullptr))return false;
        const auto* e=call->arguments[0];
        if(!e||bool(e->facts)!=bool(a.sink))return false;
        if(index==0||index==2) {
            if(e->kind!=ExprKind::Literal)return false;
            const auto& lit=static_cast<const LiteralExpr&>(*e);
            std::vector<uint64_t> scratch;
            StringLiteralFacts meta{};
            const auto units=ReadStringCodeUnits(lit,scratch,&meta);
            if(!units||meta.suffix_length||meta.element!=FundamentalType::Char||units.size()!=2||
               units[0]!=uint64_t(index?'.':'0')||units[1])return false;
            if(!a.sink)return true;
            const auto* cv=e->facts->conversion;
            return cv&&cv->constructor&&PatternOf(cv->constructor)==view_constructor_pattern(2)&&
                same_type(cv->target,views_.entries[0].instance->type)&&!cv->after&&!cv->ambiguous;
        }
        if(e->kind!=ExprKind::FunctionalCast)return false;
        const auto& cast=static_cast<const FunctionalCastExpr&>(*e);
        if(cast.type.size!=1||!writer_type(a.scope,cast.type[0],false)||cast.compound_type||cast.aggregate||
           cast.compound_storage||cast.compound_static||cast.compound_static_copy||cast.braced||cast.arguments.size!=2)
            return false;
        if(a.sink) {
            const auto* target=writer_selected(e);
            if(!target||PatternOf(target)!=view_constructor_pattern(1)||
               !same_type(e->facts->type,views_.entries[0].instance->type))return false;
        }
        const auto* data=cast.arguments[0];
        const auto* size=cast.arguments[1];
        if(index==1)return emit_ref(a,data,S::Text)&&emit_ref(a,emit_cast(a,size),S::Actual);
        if(index==3)return emit_pair(a,data,K::OP_PLUS,S::Text,S::Start)&&emit_ref(a,size,S::Span);
        const auto* n=emit_binary(a,size,K::OP_MINUS);
        return index==4&&emit_pair(a,data,K::OP_PLUS,S::Buffer,S::Cursor)&&n&&
            emit_buffer_size(a,n->left)&&emit_ref(a,n->right,S::Cursor);
    }
    const ConditionalExpr* emit_choice(const EmitFrame& a,const Expr* e) {
        return emit_node(a,e,ExprKind::Conditional)?static_cast<const ConditionalExpr*>(e):nullptr;
    }
    bool emit_negative(const EmitFrame& a,const Expr* e,EmitSlot value) {
        if(!emit_node(a,e,ExprKind::Unary))return false;
        const auto& n=static_cast<const UnaryExpr&>(*e);
        return n.op==TokenKind::OP_MINUS&&!n.alternative&&emit_ref(a,n.operand,value);
    }
    bool emit_fraction(EmitFrame& a,const Stmt* stmt) {
        using S=EmitSlot;
        using K=TokenKind;
        const auto* body=search_block(stmt,8);
        if(!body)return false;
        const auto& s=body->items;
        const Expr* init=nullptr;
        if(!emit_local(a,s[0],S::Leading,init))return false;
        const auto* x=emit_choice(a,init);
        const auto* cap=emit_branch(s[1]);
        const auto* set=cap?emit_binary(a,search_expr(cap->then_branch),K::OP_ASS,true):nullptr;
        if(!x||!cap||!set||!emit_test(a,x->condition,K::OP_LT,S::Split)||
           !emit_negative(a,emit_cast(a,x->then_expr),S::Split)||!emit_value(a,x->else_expr,"0")||
           !emit_pair(a,cap->condition.expression,K::OP_GT,S::Leading,S::Places)||
           !emit_ref(a,set->left,S::Leading)||!emit_ref(a,set->right,S::Places)||
           !emit_ref(a,emit_pad(a,s[2]),S::Leading)||!emit_local(a,s[3],S::Start,init))return false;
        x=emit_choice(a,init);
        if(!x||!emit_test(a,x->condition,K::OP_LT,S::Split)||!emit_value(a,x->then_expr,"0")||
           !emit_ref(a,x->else_expr,S::Actual)||!emit_local(a,s[4],S::Span,init)||
           !emit_pair(a,emit_cast(a,init),K::OP_MINUS,S::Count,S::Start))return false;
        const auto* clamp=emit_branch(s[5]);
        const auto* cond=clamp?emit_binary(a,clamp->condition.expression,K::OP_GT):nullptr;
        const auto* resize=clamp?emit_binary(a,search_expr(clamp->then_branch),K::OP_ASS,true):nullptr;
        const auto* nonempty=emit_branch(s[6]);
        const auto* trailing=emit_binary(a,emit_pad(a,s[7]),K::OP_MINUS);
        return cond&&resize&&nonempty&&trailing&&emit_ref(a,cond->left,S::Span)&&
            emit_pair(a,cond->right,K::OP_MINUS,S::Places,S::Leading)&&emit_ref(a,resize->left,S::Span)&&
            emit_pair(a,resize->right,K::OP_MINUS,S::Places,S::Leading)&&
            emit_ref(a,nonempty->condition.expression,S::Span)&&emit_send(a,nonempty->then_branch,3)&&
            emit_pair(a,trailing->left,K::OP_MINUS,S::Places,S::Leading)&&emit_ref(a,trailing->right,S::Span);
    }
    const Expr* emit_prepend(const EmitFrame& a,const Stmt* s) {
        using K=TokenKind;
        const auto* set=emit_binary(a,search_expr(s),K::OP_ASS,true);
        if(!set||!emit_node(a,set->left,ExprKind::Subscript))return nullptr;
        const auto& sub=static_cast<const SubscriptExpr&>(*set->left);
        if(sub.extended_subscript||!sub.multi_arguments.empty()||!emit_ref(a,sub.base,EmitSlot::Buffer)||
           !emit_node(a,sub.index,ExprKind::Unary))return nullptr;
        const auto& dec=static_cast<const UnaryExpr&>(*sub.index);
        return dec.op==K::OP_DEC&&!dec.alternative&&emit_ref(a,dec.operand,EmitSlot::Cursor)?set->right:nullptr;
    }
    bool emit_exponent(EmitFrame& a,const Stmt* stmt) {
        using S=EmitSlot;
        using K=TokenKind;
        const auto* body=search_block(stmt,8);
        if(!body)return false;
        const auto& s=body->items;
        const Expr* init=nullptr;
        if(!emit_local(a,s[0],S::Buffer,init)||!emit_local(a,s[1],S::Cursor,init)||!emit_buffer_size(a,init)||
           !emit_local(a,s[2],S::Magnitude,init)||!s[3]||s[3]->kind!=StmtKind::Do||s[3]->selection_init)return false;
        const auto* magnitude=emit_choice(a,init);
        const auto& loop=static_cast<const DoStmt&>(*s[3]);
        const auto* repeat=search_block(loop.body,2);
        if(!magnitude||!repeat||!emit_test(a,magnitude->condition,K::OP_LT,S::Exponent)||
           !emit_negative(a,magnitude->then_expr,S::Exponent)||!emit_ref(a,magnitude->else_expr,S::Exponent)||
           !emit_ref(a,loop.condition,S::Magnitude))return false;
        const auto* digit=emit_cast(a,emit_prepend(a,repeat->items[0]),false);
        const auto* add=emit_binary(a,digit,K::OP_PLUS);
        const auto* reduce=emit_binary(a,search_expr(repeat->items[1]),K::OP_DIVASS,true);
        if(!add||!reduce||!emit_value(a,add->left,"'0'")||
           !emit_test(a,add->right,K::OP_MOD,S::Magnitude,"10")||!emit_ref(a,reduce->left,S::Magnitude)||
           !emit_value(a,reduce->right,"10"))return false;
        const auto* pad=emit_branch(s[4]);
        const auto* cond=pad?emit_binary(a,pad->condition.expression,K::OP_LAND):nullptr;
        const auto* mark=cond?emit_binary(a,bare(cond->left),K::OP_LOR):nullptr;
        const auto* width=cond?emit_binary(a,cond->right,K::OP_EQ):nullptr;
        const auto* last=width?emit_binary(a,width->right,K::OP_MINUS):nullptr;
        const auto* sign=emit_choice(a,emit_prepend(a,s[5]));
        return mark&&last&&sign&&emit_test(a,mark->left,K::OP_EQ,S::Mark,"'e'")&&
            emit_test(a,mark->right,K::OP_EQ,S::Mark,"'E'")&&emit_ref(a,width->left,S::Cursor)&&
            emit_buffer_size(a,last->left)&&emit_value(a,last->right,"1")&&
            emit_value(a,emit_prepend(a,pad->then_branch),"'0'")&&emit_test(a,sign->condition,K::OP_LT,S::Exponent)&&
            emit_value(a,sign->then_expr,"'-'")&&emit_value(a,sign->else_expr,"'+'")&&
            emit_ref(a,emit_prepend(a,s[6]),S::Mark)&&emit_send(a,s[7],4);
    }
    bool emit_body(EmitFrame& a) {
        using S=EmitSlot;
        using K=TokenKind;
        const auto* f=a.fn;
        if(!f||!f->member||!f->has_implicit_object()||!f->defined||!f->is_inline||!f->inline_member||
           !f->is_constexpr||f->is_consteval||f->nothrow||f->noexcept_pending||f->used||f->is_operator||
           f->is_virtual||f->explicit_object||f->c_linkage||f->deleted||f->implicit||f->defaulted||
           f->contracts||f->default_arguments||f->extern_instantiation||f->explicit_instantiation||
           f->explicit_specialization||f->unavailable||f->overloadable||f->gnu_inline||f->always_inline||
           !explicit_abi_supported(f)||!f->scope||f->scope->entity!=f||f->scope->directives||
           !f->body||f->body->try_block||f->body->ctor_initializer||f->body->reserved_call||
           !f->body->body||f->body->body->items.size!=6)return false;
        const auto* t=f->type;
        const auto* p=f->scope->bindings;
        if(!checked_type(t)||t->kind!=TypeKind::Function||t->cv||t->variadic||t->function_cv!=kConst||
           t->param_count!=1||!t->params||!checked_type(t->params[0])||
           t->params[0]->kind!=TypeKind::LValueReference||!IsVoid(t->element)||!p||p->next||
           !exchange_parameter(f->scope,p,p->name,t->params[0]))return false;
        a.out=p->entity;
        const auto& s=f->body->body->items;
        const Expr* init=nullptr;
        if(!emit_local(a,s[0],S::Split,init)||!emit_ref(a,init,S::Point)||
           !emit_local(a,s[1],S::Actual,init))return false;
        const auto* cap=emit_choice(a,init);
        const auto* integral=emit_branch(s[2],true);
        const auto* positive=integral?search_block(integral->else_branch,2):nullptr;
        if(!cap||!positive||!emit_pair(a,cap->condition,K::OP_LT,S::Split,S::Count)||
           !emit_ref(a,cap->then_expr,S::Split)||!emit_ref(a,cap->else_expr,S::Count)||
           !emit_test(a,integral->condition.expression,K::OP_LE,S::Split)||
           !emit_send(a,integral->then_branch,0)||!emit_send(a,positive->items[0],1)||
           !emit_pair(a,emit_cast(a,emit_pad(a,positive->items[1])),K::OP_MINUS,S::Split,S::Actual))return false;
        const auto* dot=emit_branch(s[3]);
        const auto* fraction=emit_branch(s[4]);
        const auto* exponent=emit_branch(s[5]);
        return dot&&fraction&&exponent&&emit_pair(a,dot->condition.expression,K::OP_LOR,S::Places,S::Alternate)&&
            emit_send(a,dot->then_branch,2)&&emit_ref(a,fraction->condition.expression,S::Places)&&
            emit_fraction(a,fraction->then_branch)&&emit_ref(a,exponent->condition.expression,S::Mark)&&
            emit_exponent(a,exponent->then_branch);
    }
    bool emit_projection(const FunctionEntity* f,const Binding* arg,const CallExpr& call,
                         const FunctionEntity* target) {
        using K=TokenKind;
        const auto* decl=f->parameters->parameters[1];
        if(!emit_.record||!emitter_member(target->primary)||!arg->type||arg->type->kind!=TypeKind::LValueReference||
           !arg->type->element||arg->type->element->cv!=kConst||
           decl->specifiers.size!=2||
           !search_word(decl->specifiers[0],K::KW_CONST)||decl->specifiers[1].kind!=DeclSpecKind::Name||
           !cast_reference_declarator(decl->declarator,K::OP_AMP,false,false))return false;
        const auto* n=decl->specifiers[1].name;
        if(!plain_name(n)||n->typename_keyword||n->components.size<2||n->components.size>5||
           !element_namespace(f->scope,n,emit_.record->owner,n->components.size-1)||
           call.callee->kind!=ExprKind::Member)return false;
        if(formatting_.primary) {
            const auto* first=formatting_.entries[0].alias;
            const unsigned slot=first&&first->name==n->last().identifier?0:1;
            auto& entry=formatting_.entries[slot];
            if(!entry.alias||entry.alias->name!=n->last().identifier||
               !same_type(entry.alias->type,arg->type->element->unqualified)||
               !formatter_layout(entry,slot)||entry.method!=target->primary)return false;
        }else if(n->last().identifier!=emit_.record->name||
                 !same_type(arg->type->element->unqualified,emit_.record->type))return false;
        const auto& member=static_cast<const MemberExpr&>(*call.callee);
        if(member.op!=K::OP_DOT||!expected_param_name(member.member,target->name)||
           !writer_id(member.base,arg->entity,true)||!same_type(member.base->facts->type,arg->type->element))
            return false;
        const auto* cv=call.callee->facts->conversion;
        return !cv||(cv->form==ConversionForm::Reference&&!cv->argument&&!cv->after&&!cv->ambiguous&&
                     !cv->constructor&&same_type(cv->target,arg->type));
    }
    bool emit_enroll(const FunctionEntity* f,const FunctionEntity* sink,const Type* arg) {
        const auto* source=emit_.pattern;
        EmitFrame frame=emit_.declarations;
        if(formatting_.primary) {
            const auto& entry=formatting_.entries[f&&f->primary==formatting_.entries[0].method?0:1];
            source=entry.method;
            frame=entry.frame;
        }
        if(!source||!f||!sink||f->primary!=source||f->templated||!f->instantiated||!f->definition_demanded||
           f->instantiation!=FactState::Done||f->definition_location!=source->definition_location||
           f->owner!=source->owner||f->name!=source->name||f->parameters!=source->parameters||
           !f->body||f->body->body==source->body->body||!ArgumentsOf(f)||!same_type(ArgumentsOf(f)[0],arg))
            return false;
        frame.fn=f;
        frame.sink=sink;
        if(!emit_body(frame)||!same_type(f->type->params[0]->element,arg)||!frame.pad||
           frame.pad->primary!=emit_.block||!writer_enroll(frame.pad,sink,arg)||
           !emit_instances_.insert(f).second)return false;
        auto& edges=view_inputs_[f];
        for(unsigned i=0;i<5;++i) {
            edges.push_back({view_constructor_pattern(i==0||i==2?2:1)});
            edges.push_back({sink,ViewOp::Exact});
            if(i>=1&&i<=3)edges.push_back({frame.pad,ViewOp::Exact});
        }
        return true;
    }
