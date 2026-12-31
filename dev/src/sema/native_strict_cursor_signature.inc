// SPDX-License-Identifier: Apache-2.0
    enum class CursorType {
        None,Unit,Self,SelfRef,Other,Int,Sentinel,Diff,Boolean,Void,Result,Pointer,Base,BaseRef,
        Owner,Position,Item,Transfer,Stream,Buffer,Proxy,Auto,UnitRef
    };
    enum CursorFlags : unsigned {
        CursorConst=1, CursorFriend=2, CursorSafe=4, CursorL=8, CursorR=16,
        CursorDefault=32, CursorExplicit=64, CursorPrivate=128, CursorRegular=256,
        CursorMoveSource=512, CursorMoveCurrent=1024, CursorStar=2048, CursorCopy=4096, CursorIndex=8192,
        CursorRandom=16384, CursorBoth=32768, CursorPointer=65536
    };
    static bool cursor_ptr(const Declarator* d,TokenKind k) {
        if(!d)return k==TokenKind::KW_VOID;
        if(d->attributes||d->nested||d->c_prototype_star||d->c_nested_type_attributes||d->pack!=PackPosition::None)
            return false;
        if(k==TokenKind::KW_VOID)return d->pointers.empty();
        if(d->pointers.size!=1)return false;
        const auto& p=d->pointers[0];
        return p.kind==k&&p.cv.empty()&&!p.atomic&&!p.class_name&&!p.alternative;
    }
    bool cursor_type(CursorFrame& a,CursorType role,const Type* t,const DeclSpecifier* spec,unsigned count,
                     const Declarator* fn) {
        using T=CursorType;
        using K=TokenKind;
        const bool cv=role==T::Other||role==T::Item||role==T::BaseRef||role==T::UnitRef;
        const bool lref=cv||role==T::Owner||role==T::SelfRef||role==T::Stream;
        const bool pointer=role==T::Buffer;
        if(count!=1+unsigned(cv)||!checked_type(t)||t->cv||
           !cursor_ptr(fn,lref?K::OP_AMP:pointer?K::OP_STAR:role==T::Transfer?K::OP_LAND:K::KW_VOID))return false;
        if(lref||pointer||role==T::Transfer) {
            if(t->kind!=(lref?TypeKind::LValueReference:pointer?TypeKind::Pointer:TypeKind::RValueReference)||
               !checked_type(t->element)||t->element->cv!=(cv?kConst:0))return false;
            t=t->element;
        }
        if(cv) {
            if(!cursor_keyword(*spec,K::KW_CONST)||!t->unqualified)return false;
            ++spec;
            t=t->unqualified;
        }
        if(role==T::Boolean||role==T::Void||role==T::Int)
            return cursor_keyword(*spec,role==T::Boolean?K::KW_BOOL:role==T::Int?K::KW_INT:K::KW_VOID)&&
                t->kind==TypeKind::Fundamental&&t->fundamental==(role==T::Boolean?FundamentalType::Bool:
                    role==T::Int?FundamentalType::Int:FundamentalType::Void);
        if(role==T::Auto)return spec->kind==DeclSpecKind::DecltypeAuto&&t==analyzer_.decltype_auto_placeholder();
        const auto* n=spec->kind==DeclSpecKind::Name?spec->name:nullptr;
        if(role==T::Item||role==T::Transfer||role==T::Position) {
            if(!plain_name(n)||n->components.size!=2)return false;
            const auto* id=n->last().identifier;
            return cursor_nested(n,a.first(),id,t,a.unit())&&(role==T::Position?cursor_role(a,0,id):
                id==cursors_.traits.names[1]);
        }
        if(role==T::Other||role==T::Self||role==T::SelfRef)
            return expected_param_name(n,a.cls->name)&&same_type(t,a.cls->type);
        if(role==T::Sentinel||role==T::Proxy) {
            const auto* c=role==T::Sentinel?cursors_.sentinel:cursors_.types[Cursors::Proxy];
            return c&&expected_param_name(n,c->name)&&same_type(t,c->type);
        }
        if(role==T::Unit||role==T::UnitRef||role==T::Owner)
            return expected_param_name(n,a.first())&&same_type(t,a.unit());
        const auto i=role==T::Diff?4:role==T::Result?6:role==T::Pointer?5:role==T::Buffer?7:role==T::Stream?8:0;
        return a.alias(i)&&expected_param_name(n,a.alias(i))&&same_type(t,a.types[i]->type);
    }
    bool cursor_arguments(CursorFrame& a,const FunctionEntity* f,CursorType first,CursorType second) {
        using T=CursorType;
        const auto* p=f->parameters;
        const unsigned count=first==T::None?0:second==T::None?1:2;
        if(!p||p->has_defaults||p->ellipsis||p->c_identifier_list||p->c_prototype_star||
           p->parameters.size!=count||f->type->param_count!=count||(count&&!f->type->params))return false;
        a.arg=nullptr;a.second=nullptr;a.local=nullptr;
        for(unsigned i=0;i<count;++i) {
            const auto* d=p->parameters[i];
            const auto role=i?second:first;
            if(!d||d->explicit_object||d->default_argument||!cursor_type(a,role,f->type->params[i],
               d->specifiers.data,d->specifiers.size,d->declarator))return false;
            const auto* fn=d->declarator;
            if(role==T::Int||role==T::Sentinel) {
                if(fn)return false;
                continue;
            }
            if(!fn||fn->abstract||!fn->suffixes.empty()||!plain_name(fn->name)||fn->name->qualified()||fn->name->typename_keyword)
                return false;
            const auto* id=fn->name->last().identifier;
            if(!id||id==a.arg||id==a.field||id==a.counter||id==a.first()||id==a.policy||id==a.cls->name||
               (!f->constructor&&graph_.names.find(a.cls->scope,id)))return false;
            if(i)a.second=id;else a.arg=id;
        }
        if(!f->scope)return !count;
        auto* arg=f->scope->bindings;
        for(unsigned i=0;i<count;++i,arg=arg->next) {
            if(!arg||arg->kind!=BindingKind::Parameter||!arg->entity||arg->entity->owner!=f->scope||
               arg->entity->kind!=EntityKind::Parameter||!same_type(arg->type,arg->entity->type)||
               !same_type(arg->type,f->type->params[i])||arg->name!=(i?a.second:a.arg)||
               (arg->name?!exchange_parameter(f->scope,arg,arg->name,arg->type):bool(arg->declared_in)))return false;
        }
        return !arg;
    }
    bool cursor_qualifiers(CursorFrame& a,const FunctionEntity* f,const DeclaratorSuffix& suffix,unsigned flags) {
        using K=TokenKind;
        using Q=FunctionQualifierKind;
        using X=CursorOp;
        const auto& q=suffix.qualifiers;
        unsigned i=0;
        if(flags&CursorConst) {
            if(i==q.size||q[i].kind!=Q::Cv||q[i++].token!=K::KW_CONST)return false;
        }
        if(flags&(CursorL|CursorR)) {
            if(i==q.size||q[i].kind!=Q::Ref||q[i++].token!=(flags&CursorL?K::OP_AMP:K::OP_LAND))return false;
        }
        const bool pending=flags&(CursorMoveSource|CursorMoveCurrent|CursorStar|CursorCopy|CursorIndex);
        if(f->noexcept_pending!=pending||f->nothrow!=bool(flags&CursorSafe)||
           f->type->function_cv!=((flags&CursorConst)?kConst:0))return false;
        if(pending||(flags&CursorSafe)) {
            if(i==q.size||q[i].kind!=Q::Noexcept||q[i].has_operand!=pending)return false;
            if(pending) {
                const auto* test=expected_noexcept(q[i].noexcept_operand);
                if(!test||test->facts)return false;
                const auto* e=test->operand;
                if(flags&CursorStar) {if(!cursor_tree(a,e,{X::Deref,X::Current}))return false;}
                else if(flags&CursorCopy) {if(!cursor_tree(a,e,{X::NewUnit,X::Current}))return false;}
                else if(flags&CursorIndex) {if(!cursor_tree(a,e,{X::At,X::Current,X::First}))return false;}
                else if(!cursor_tree(a,e,{X::NewUnit,X::Xvalue,(flags&CursorMoveCurrent)?X::Current:X::First}))return false;
            }
            ++i;
        }
        const auto* pred=NativeStrictTemplateAudit::dormant_condition(analyzer_,f);
        const auto* clause=RequiresClause(&suffix);
        if(bool(pred)!=bool(clause)||(pred&&(pred->head||pred->normalized||pred->normalization_state!=FactState::NotStarted||
           pred->type_constraint_count||pred->trailing!=clause||pred->definition)))return false;
        if(flags&(CursorRandom|CursorBoth|CursorPointer)) {
            if(i==q.size||q[i].kind!=Q::Requires||!q[i].noexcept_operand||
               q[i].noexcept_operand->kind!=ExprKind::Paren||q[i].noexcept_operand->facts)return false;
            const auto* e=static_cast<const ParenExpr*>(q[i++].noexcept_operand)->inner;
            if((flags&CursorPointer)?!cursor_guard(a,e,a.first(),-2):!iterator_id(e,a.flag[flags&CursorRandom?1:2]))
                return false;
        }
        return i==q.size;
    }
    bool cursor_signature(CursorFrame& a,const Decl* d,unsigned flags,TokenKind op,CursorType result,
                          CursorType first=CursorType::None,CursorType second=CursorType::None) {
        using K=TokenKind;
        const bool ctor=result==CursorType::None;
        const bool def=flags&CursorDefault;
        const bool fr=flags&CursorFriend;
        if(!d||!step(d->location)||d->kind!=(ctor?DeclKind::SpecialMember:DeclKind::Function))return false;
        const auto* init=ctor?static_cast<const SpecialMemberDecl*>(d):nullptr;
        const auto* method=ctor?nullptr:static_cast<const FunctionDecl*>(d);
        const auto* b=ctor?init->declared:method->declared;
        const auto* f=function(b);
        const auto* fn=ctor?init->declarator:method->declarator;
        const auto& body=ctor?init->body:method->body;
        const auto& specs=ctor?init->specifiers:method->specifiers;
        if(!cursor_idle(f)||!f->defined||!f->is_inline||f->is_virtual||f->implicit||f->constructor!=ctor||
           f->destructor||f->is_static||f->templated||f->member==fr||!binding_identity(b)||b->name!=f->name||
           b->declared_in!=f->owner||bool(f->befriending)!=fr||(fr&&f->befriending->entity!=a.cls)||f->owner!=(fr?cursors_.api:a.cls->scope)||
           f->defaulted!=def||f->is_explicit!=bool(flags&CursorExplicit)||f->is_constexpr==bool(flags&CursorRegular)||
           b->hidden||b->invisible!=fr||b->introduced_by_using||b->kind!=BindingKind::Function||
           b->entity!=f||!same_type(b->type,f->type)||(!fr&&b->access!=(flags&CursorPrivate?Access::Private:Access::Public))||
           !fn||fn->abstract||fn->nested||fn->attributes||fn->suffixes.size!=1||!fn->name||
           fn->suffixes[0].kind!=DeclaratorSuffixKind::Function||fn->suffixes[0].parameters!=f->parameters||
           body.reserved_call||body.try_block||bool(body.body)==def||bool(body.ctor_initializer)!=(ctor&&!def)||
           (def?bool(f->scope):(!f->scope||f->body!=&body||f->scope->directives||
               f->scope->entity!=f||f->scope->kind!=ScopeKind::Function||f->scope->parent!=a.cls->scope))||
           (ctor?bool(init->attributes):bool(method->attributes)))return false;
        unsigned index=0;
        bool ce=false,ex=false;
        if(fr&&(!specs.size||!cursor_keyword(specs[index++],K::KW_FRIEND)))return false;
        while(index<specs.size&&specs[index].kind==DeclSpecKind::Keyword) {
            if(!ce&&cursor_keyword(specs[index],K::KW_CONSTEXPR))ce=true;
            else if(!ex&&cursor_keyword(specs[index],K::KW_EXPLICIT))ex=true;
            else break;
            ++index;
        }
        if(ce!=f->is_constexpr||ex!=f->is_explicit)return false;
        if(ctor) {
            if(index!=specs.size||!cursor_ptr(fn,K::KW_VOID)||init->name!=fn->name||!expected_param_name(fn->name,a.cls->name)||
               !IsVoid(f->type->element)||init->definition==def||bool(init->initializer)!=def||
               (def&&(init->initializer->kind!=InitializerKind::Default||init->initializer->expression||
                     !init->initializer->arguments.empty())))return false;
        }else {
            if(!cursor_type(a,result,f->type->element,specs.data+index,specs.size-index,fn))return false;
            if(op==K::KW_VOID) {
                if(f->is_operator||!expected_param_name(fn->name,f->name))return false;
                a.prev=f->name;
            }else if(!f->is_operator||f->operator_token!=op||!cursor_operator(fn->name,op))return false;
        }
        a.from=def?a.cls->scope:f->scope;
        return cursor_arguments(a,f,first,second)&&cursor_qualifiers(a,f,fn->suffixes[0],flags)&&
            cursors_.functions.insert(f).second;
    }
