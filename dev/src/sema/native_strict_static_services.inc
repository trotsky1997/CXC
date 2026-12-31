// SPDX-License-Identifier: Apache-2.0
// Formation of stateless, non-template byte operations is distinct from
// execution. Retain every exact function identity outside definitions_.
// A call or address demand needs runtime extent/alias proofs, never just
// the result of this structural walk.
    std::unordered_set<const FunctionEntity*> deferred_byte_operations_;

    bool service_byte_type(const Type* t,bool allow_void=false) {
        if(!checked_type(t)||(t->cv&~kConst)||t->dependence==2)return false;
        if(t->kind==TypeKind::Fundamental)
            return scalar(t,allow_void)||wide_unsigned(t)||t->fundamental==FundamentalType::Char||
                t->fundamental==FundamentalType::UnsignedChar;
        return (t->kind==TypeKind::Pointer||t->kind==TypeKind::LValueReference)&&
            checked_type(t->element)&&t->element->kind==TypeKind::Fundamental&&
            !(t->element->cv&~kConst)&&t->element->fundamental==FundamentalType::Char;
    }
    static bool service_void_pointer(const Type* t,unsigned cv) {
        return t&&t->kind==TypeKind::Pointer&&!t->cv&&t->element&&t->element->cv==cv&&IsVoid(t->element);
    }
    bool byte_definition(const FunctionDecl& d,const FunctionEntity* f) {
        if(summaries_||!f||!f->defined||!f->is_inline||!f->nothrow||f->noexcept_pending||
           f->deleted||f->is_consteval||f->explicit_object||f->is_virtual||f->implicit||
           f->templated||f->instantiated||f->explicit_specialization||f->explicit_instantiation||
           f->extern_instantiation||f->unanalyzed_body||!f->scope||f->scope->kind!=ScopeKind::Function||
           f->scope->entity!=f||!f->body||!f->body->body||f->body->body!=d.body.body||
           d.attributes||d.body.ctor_initializer||d.body.try_block||d.body.reserved_call||
           !binding_identity(d.declared)||!explicit_abi_supported(f)||!checked_type(f->type))return false;
        const auto* sig=f->type->canonical;
        if(sig->kind!=TypeKind::Function||sig->function_cv||sig->variadic||!sig->param_count||
           sig->param_count>3||!f->parameters||f->parameters->parameters.size!=sig->param_count)return false;
        for(uint32_t i=0;i<sig->param_count;++i) {
            const auto* p=f->parameters->parameters[i];
            if(!p||p->explicit_object||p->default_argument||(f->default_arguments&&f->default_arguments[i])||
               !checked_type(sig->params[i]))return false;
        }
        return true;
    }
    // A const-correct overload that only forwards its void pointer, int
    // and size arguments to a single external C declaration. The symbol
    // remains outside the runtime call domain even when signatures match.
    bool byte_bridge(const FunctionDecl& d,const FunctionEntity* f) {
        if(!f||!f->is_inline||f->member||f->c_linkage||!f->type||!f->type->canonical||
           f->type->canonical->kind!=TypeKind::Function||f->type->canonical->param_count!=3||
           !byte_definition(d,f)||d.body.body->items.size!=1)return false;
        const auto* sig=f->type->canonical;
        const auto* result=sig->element;
        const auto* first=sig->params[0];
        const auto* arg=sig->params[1];
        if(!checked_type(result)||!same_type(first,result)||
           (!service_void_pointer(first,0)&&!service_void_pointer(first,kConst))||
           arg->kind!=TypeKind::Fundamental||arg->fundamental!=FundamentalType::Int||
           !wide_unsigned(sig->params[2]))return false;
        const auto* statement=d.body.body->items[0];
        if(!statement||statement->kind!=StmtKind::Return)return false;
        const auto* e=bare(static_cast<const ValueStmt*>(statement)->value);
        if(!e||e->kind!=ExprKind::Call||!e->facts||!(e->facts->flags&kDirectCall)||
           !e->facts->entity||e->facts->entity->kind!=EntityKind::Function)return false;
        const auto* callee=static_cast<const FunctionEntity*>(e->facts->entity);
        const auto& call=static_cast<const CallExpr&>(*e);
        if(!bare(call.callee)||bare(call.callee)->kind!=ExprKind::Id||call.arguments.size!=3||
           !callee->c_linkage||!callee->nothrow||callee->member||callee->defined||
           callee->templated||callee->instantiated||!checked_type(callee->type))return false;
        const auto* target=callee->type->canonical;
        if(target->kind!=TypeKind::Function||target->param_count!=3||target->variadic||
           !service_void_pointer(target->element,0)||!service_void_pointer(target->params[0],kConst)||
           !same_type(target->params[1],arg)||!same_type(target->params[2],sig->params[2])||
           !same_type(e->facts->type,target->element))return false;
        for(uint32_t i=0;i<3;++i) {
            const auto* p=named(call.arguments[i]);
            if(!step(d.location)||!p||p->kind!=EntityKind::Parameter||p->owner!=f->scope||
               !same_type(p->type,sig->params[i]))return false;
        }
        if(!deferred_byte_operations_.insert(f).second)return false;
        ++out_.byte_bridge_declaration_checks;
        return true;
    }
    bool static_byte_alias(const AliasDecl& alias,const Scope* scope) {
        auto* b=alias.declared;
        if(!alias.name||!alias.type||alias.attributes||!b||b->kind!=BindingKind::TypeAlias||
           b->name!=alias.name||b->declared_in!=scope||b->access!=Access::Public||b->aligned_alias||
           !binding_identity(b)||b->entity->kind!=EntityKind::Typedef||
           !same_type(b->entity->type,b->type)||b->type->kind!=TypeKind::Fundamental||b->type->cv||
           (b->type->fundamental!=FundamentalType::Char&&b->type->fundamental!=FundamentalType::Int))
            return false;
        const auto* entry=graph_.names.find(scope,b->name);
        return entry&&entry->type==b&&!entry->functions&&!entry->tag;
    }
    bool static_byte_base(const ClassSpecifier& written,const ClassEntity* cls) {
        const auto& spec=written.bases[0];
        const auto* b=cls->bases;
        if(!b||b->next||cls->base_count!=1||b->is_virtual||b->dependent||b->offset||
           b->access!=Access::Public||spec.is_virtual||spec.pack||spec.dependent||
           (spec.has_access&&spec.access!=TokenKind::KW_PUBLIC)||!plain_name(spec.name)||
           spec.name->qualified()||!b->base||b->base->kind!=EntityKind::Class)return false;
        const auto* base=static_cast<const ClassEntity*>(b->base);
        if(!static_scalar_classes_.contains(base)||!base->empty||base->base_count||
           base->name!=spec.name->last().identifier||base->owner!=cls->owner)return false;
        const auto* entry=graph_.names.find(base->owner,base->name);
        return entry&&entry->tag&&entry->tag->entity==base&&binding_identity(entry->tag);
    }
    // A byte-service expression may only read its own arguments and
    // (inside the canonical search loop) its own automatic index. No
    // definitions are added to the execution queue by this walk.
    bool service_expr(const Expr* e,const FunctionEntity* f,const Entity* index,unsigned depth=0) {
        if(!e||depth>12||!step(e->location)||!e->facts||
           (e->facts->flags&(kDependentUse|kValueDependentUse|kOperatorCall|kUserConverted|kUserLiteral)))
            return false;
        const auto next=[&](const Expr* child){return service_expr(child,f,index,depth+1);};
        if(e->kind==ExprKind::KeywordLiteral)
            return static_cast<const KeywordLiteralExpr&>(*e).keyword==TokenKind::KW_NULLPTR;
        const auto* t=e->facts->type;
        if(!service_byte_type(t)&&!service_void_pointer(t,0))return false;
        switch(e->kind) {
        case ExprKind::Literal:{
            uint64_t n=1;return literal_int32(e,n)&&n==0;
        }
        case ExprKind::Id:{
            const auto* arg=named(e);
            return arg&&((arg==index&&wide_unsigned(arg->type))||
                (arg->kind==EntityKind::Parameter&&arg->owner==f->scope&&service_byte_type(arg->type)));
        }
        case ExprKind::Paren:return next(static_cast<const ParenExpr&>(*e).inner);
        case ExprKind::Cast:{
            const auto& cast=static_cast<const CastExpr&>(*e);
            return cast.cast==TokenKind::KW_STATIC_CAST&&next(cast.operand);
        }
        case ExprKind::Conditional:{
            const auto& q=static_cast<const ConditionalExpr&>(*e);
            return next(q.condition)&&next(q.then_expr)&&next(q.else_expr);
        }
        case ExprKind::Subscript:{
            const auto& sub=static_cast<const SubscriptExpr&>(*e);
            return index&&!sub.extended_subscript&&!sub.multi_arguments.size&&
                named(sub.index)==index&&next(sub.index)&&next(sub.base);
        }
        case ExprKind::Binary:{
            const auto& b=static_cast<const BinaryExpr&>(*e);
            return (b.op==TokenKind::OP_EQ||b.op==TokenKind::OP_LT||
                    (b.op==TokenKind::OP_PLUS&&index&&named(b.right)==index))&&next(b.left)&&next(b.right);
        }
        case ExprKind::Assign:{
            const auto& b=static_cast<const BinaryExpr&>(*e);
            const auto* left=named(b.left);
            const auto* right=named(b.right);
            return !depth&&left&&right&&left->type&&right->type&&left->type->kind==TypeKind::LValueReference&&
                right->type->kind==TypeKind::LValueReference&&next(b.left)&&next(b.right);
        }
        case ExprKind::Call:{
            const auto& call=static_cast<const CallExpr&>(*e);
            const auto* callee=e->facts->entity;
            if(!(e->facts->flags&kDirectCall)||!callee||callee->kind!=EntityKind::Function||
               !bare(call.callee)||bare(call.callee)->kind!=ExprKind::Id)return false;
            const auto* fn=static_cast<const FunctionEntity*>(callee);
            if(!fn->nothrow||!checked_type(fn->type)||fn->type->kind!=TypeKind::Function||
               fn->type->variadic||fn->type->param_count!=call.arguments.size||call.arguments.size>3||
               fn->is_consteval||fn->templated||fn->instantiated||fn->deleted||fn->explicit_object)return false;
            if(fn->member) {
                if(fn->owner!=f->owner||!fn->is_static||!fn->defined||fn->is_virtual||fn==f)return false;
            } else if(!fn->c_linkage||fn->defined||!call.arguments.size)return false;
            for(const auto* arg:call.arguments)if(!next(arg))return false;
            return true;
        }
        default:return false;
        }
    }
    bool service_index_zero(const Expr* e,const Type* target) {
        if(!e||e->kind!=ExprKind::Literal||!e->facts||!int32(e->facts->type)||
           e->facts->category!=ValueCategory::PRValue||e->facts->value||e->facts->entity||
           (e->facts->flags&(kUserLiteral|kUserConverted|kDependentUse|kValueDependentUse)))return false;
        const auto& literal=static_cast<const LiteralExpr&>(*e);
        const auto* c=e->facts->conversion;
        return !literal.floating&&!literal.imaginary&&!literal.bit_int&&!literal.has_string_value&&
            c&&c->form==ConversionForm::Standard&&!c->constructor&&c->first==LvalueTransform::None&&
            c->second==ValueConversion::IntegralConversion&&c->rank==ConversionRank::Conversion&&
            same_type(c->target,target);
    }
    bool service_search(const ForStmt& loop,const FunctionEntity* f) {
        if(!loop.init_declaration||loop.init_declaration->kind!=DeclKind::Simple||loop.init_expression||
           !loop.condition||loop.condition->declaration||!loop.body||loop.body->kind!=StmtKind::If)return false;
        const auto& decl=static_cast<const SimpleDecl&>(*loop.init_declaration);
        if(decl.decomposition||decl.attributes||decl.declarators.size!=1)return false;
        const auto& d=decl.declarators[0];
        const auto* i=d.declared?d.declared->entity:nullptr;
        const auto* test=bare(loop.condition->expression);
        const auto* increment=bare(loop.iteration);
        if(!i||i->kind!=EntityKind::Variable||!automatic(i)||!wide_unsigned(i->type)||i->type->cv||
           !service_index_zero(initializer(d.initializer),i->type)||!test||test->kind!=ExprKind::Binary||
           !increment||increment->kind!=ExprKind::Unary||!increment->facts||
           (increment->facts->flags&kOperatorCall)||!same_type(increment->facts->type,i->type))return false;
        const auto& b=static_cast<const BinaryExpr&>(*test);
        const auto& u=static_cast<const UnaryExpr&>(*increment);
        if(b.op!=TokenKind::OP_LT||named(b.left)!=i||!named(b.right)||
           named(b.right)->kind!=EntityKind::Parameter||!same_type(named(b.right)->type,i->type)||
           u.op!=TokenKind::OP_INC||named(u.operand)!=i||!service_expr(test,f,i))return false;
        const auto& branch=static_cast<const IfStmt&>(*loop.body);
        return !branch.else_branch&&!branch.is_constexpr&&!branch.condition.declaration&&branch.then_branch&&
            branch.then_branch->kind==StmtKind::Return&&service_expr(branch.condition.expression,f,i)&&
            service_expr(static_cast<const ValueStmt&>(*branch.then_branch).value,f,i);
    }
    bool service_body(const FunctionDecl& d,const FunctionEntity* f) {
        const auto& statements=d.body.body->items;
        if(statements.size==2) {
            const auto* first=statements[0];
            if(!first||first->kind!=StmtKind::For||!service_search(static_cast<const ForStmt&>(*first),f))return false;
        } else if(statements.size!=1)return false;
        const auto* last=statements[statements.size-1];
        if(!last)return false;
        if(last->kind==StmtKind::Expression) {
            const auto* assignment=static_cast<const ExpressionStmt*>(last)->expression;
            return statements.size==1&&IsVoid(f->type->element)&&assignment&&assignment->kind==ExprKind::Assign&&
                service_expr(assignment,f,nullptr);
        }
        return last->kind==StmtKind::Return&&service_expr(static_cast<const ValueStmt*>(last)->value,f,nullptr);
    }
    bool service_overloads(const FunctionEntity* f,const std::unordered_set<const FunctionEntity*>& methods,
                           uint32_t loc) {
        const auto* e=graph_.names.find(f->owner,f->name);
        if(!e||!e->value||e->type||e->tag||!e->functions)return false;
        bool found=false,head=false;
        size_t count=0;
        for(auto* n=e->functions;n;n=n->next) {
            const auto* b=n->binding;
            const auto* member=function(b);
            if(!step(loc)||++count>methods.size()||!member||!methods.contains(member)||
               member->owner!=f->owner||b->declared_in!=f->owner||b->name!=f->name||
               b->access!=Access::Public||!binding_identity(b))return false;
            if(e->value==b)head=true;
            if(member==f) {
                if(found)return false;
                found=true;
            }
        }
        return found&&head;
    }
    bool static_byte_class(const ClassDecl& decl) {
        const auto& spec=decl.specifier;
        const auto* w=spec.kind==DeclSpecKind::Class?spec.class_specifier:nullptr;
        if(summaries_||!w||w->key!=TokenKind::KW_STRUCT||!plain_name(w->name)||w->name->qualified()||
           w->final||w->attributes||w->pack||!w->has_base_clause||w->bases.size!=1||
           w->members.empty()||w->members.size>64)return false;
        const ClassEntity* cls=nullptr;
        std::unordered_set<const FunctionEntity*> methods;
        for(auto* d:w->members) {
            if(!d||!step(decl.location))return false;
            if(d->kind==DeclKind::Alias)continue;
            if(d->kind==DeclKind::Access) {
                if(static_cast<const AccessDecl*>(d)->access!=TokenKind::KW_PUBLIC)return false;
                continue;
            }
            if(d->kind!=DeclKind::Function)return false;
            const auto& method=static_cast<const FunctionDecl&>(*d);
            const auto* b=method.declared;
            const auto* f=function(b);
            if(!byte_definition(method,f)||!f->member||!f->is_static||!f->inline_member||f->constructor||
               f->destructor||f->has_implicit_object()||!f->owner||f->owner->kind!=ScopeKind::Class||
               !f->owner->entity||f->owner->entity->kind!=EntityKind::Class||b->access!=Access::Public||
               b->declared_in!=f->owner||!f->name||f->name!=b->name||!methods.insert(f).second)return false;
            auto* actual=static_cast<const ClassEntity*>(f->owner->entity);
            if(cls&&actual!=cls)return false;
            cls=actual;
            const auto* sig=f->type->canonical;
            if(!service_byte_type(sig->element,true))return false;
            for(uint32_t i=0;i<sig->param_count;++i)if(!service_byte_type(sig->params[i]))return false;
            if(!service_body(method,f))return false;
        }
        if(!cls||!cls->scope||cls->scope->entity!=cls||cls->name!=w->name->last().identifier||
           !cls->owner||cls->owner->kind!=ScopeKind::Namespace||cls->key!=TokenKind::KW_STRUCT||
           !cls->complete||!cls->empty||cls->anonymous||cls->templ||cls->members||cls->member_count||
           cls->dynamic||cls->polymorphic||cls->user_declared_constructor||cls->members_initialized||
           cls->has_conversion_functions||cls->dependent_bases||cls->inherits_constructors||
           cls->alignment_request||cls->pack||cls->packed||cls->may_alias||!checked_type(cls->type)||
           cls->type->kind!=TypeKind::Class||cls->type->entity!=cls||cls->type->cv||cls->type->dependence==2||
           !static_byte_base(*w,cls))return false;
        const auto* entry=graph_.names.find(cls->owner,cls->name);
        const auto* tag=entry?entry->tag:nullptr;
        if(!tag||tag->kind!=BindingKind::Type||tag->entity!=cls||tag->name!=cls->name||
           tag->declared_in!=cls->owner||!binding_identity(tag))return false;
        for(auto* d:w->members)
            if(d->kind==DeclKind::Alias&&!static_byte_alias(static_cast<const AliasDecl&>(*d),cls->scope))return false;
        for(const auto* f:methods)
            if(deferred_byte_operations_.contains(f)||!service_overloads(f,methods,decl.location))return false;
        for(const auto* f:methods)deferred_byte_operations_.insert(f);
        unit_serviced_.insert(cls);
        ++out_.byte_service_class_checks;
        out_.byte_service_declaration_checks+=methods.size();
        ++out_.static_member_class_checks;
        out_.static_member_declaration_checks+=methods.size();
        return true;
    }
