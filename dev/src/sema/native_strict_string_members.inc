// SPDX-License-Identifier: Apache-2.0
// Declaration-side identities for the dormant narrow string. None of
// these bodies may be used as a runtime definition or be materialized.
    bool string_type(StringPlan::Arg want,const Type* t,const Type* input) {
        using P=StringPlan;
        using F=FundamentalType;
        const auto& s=text_owner_;
        if(!s.narrow||!s.narrow->templ||!s.narrow->templ->arguments||
           s.narrow->templ->argument_count!=3||!s.allocator||
           !checked_type(t)||t->cv||t->target!=target_model::Target::Linux)return false;
        switch(want) {
        case P::Size:return same_type(t,views_.width);
        case P::Void:return IsVoid(t);
        case P::Int:return t->kind==TypeKind::Fundamental&&t->fundamental==F::Int;
        case P::Null:return t->kind==TypeKind::Fundamental&&t->fundamental==F::NullptrT;
        case P::Bool:return t->kind==TypeKind::Fundamental&&t->fundamental==F::Bool;
        case P::Char:return same_type(t,s.narrow->templ->arguments[0]);
        case P::Owner:return same_type(t,s.narrow->type);
        case P::Heap:return same_type(t,s.allocator->type);
        case P::View:return views_.entries[0].instance&&same_type(t,views_.entries[0].instance->type);
        case P::Input:return same_type(t,input);
        case P::End:return false;
        default:break;
        }
        const auto kind=want==P::Rvalue?TypeKind::RValueReference:
            want==P::Chars||want==P::Data?TypeKind::Pointer:TypeKind::LValueReference;
        const auto* elem=t->element;
        const bool read=want==P::Read||want==P::HeapRef||want==P::SourceRef||want==P::Chars||want==P::ConstRef;
        if(t->kind!=kind||!checked_type(elem)||elem->cv!=(read?kConst:0))return false;
        const auto* type=want==P::HeapRef?s.allocator->type:want==P::SourceRef?input:
            (want==P::Rvalue||want==P::Read||want==P::Write)?s.narrow->type:s.narrow->templ->arguments[0];
        return same_type(elem->unqualified,type);
    }
    bool string_member_default(const FunctionEntity* f,unsigned k,const StringPlan::Row& row) {
        const auto* p=f->parameters->parameters[k];
        if(!p||p->explicit_object)return false;
        const auto* a=p->default_argument;
        const auto* e=f->default_arguments?f->default_arguments[k]:nullptr;
        if(!(row.defaults&(1u<<k)))return !a&&!e;
        if(!e||!a||a->kind!=InitializerKind::Assign||a->expression!=e||!a->arguments.empty())return false;
        const auto* x=e->facts;
        const auto& s=text_owner_;
        if(row.types[k+1]==StringPlan::Size) {
            if(!x)return false;
            if((row.slot==99||row.slot==107)?k==0:(row.slot>=115&&row.slot<=119)||
               (row.slot>=125&&row.slot<=134))return expected_literal(e,"0")&&!x->entity;
            return x->entity==s.limits[0]&&unqualified_id(e,s.limits[0]->name);
        }
        if(e->kind!=ExprKind::FunctionalCast)return false;
        const auto& cast=static_cast<const FunctionalCastExpr&>(*e);
        if(cast.type.size!=1||cast.braced||cast.aggregate||cast.compound_storage||cast.compound_type||
           !cast.arguments.empty())return false;
        if(row.slot==73)return x&&!x->entity&&search_word(cast.type[0],TokenKind::KW_CHAR)&&
            same_type(x->type,s.narrow->templ->arguments[0]);
        if(row.types[k+1]!=StringPlan::HeapRef||!view_named(cast.type[0],s.narrow->scope->bindings->next->name))
            return false;
        if(f->templated)return !x;
        if(!x||!x->entity||x->entity->kind!=EntityKind::Function||!same_type(x->type,s.allocator->type))return false;
        const auto* ctor=static_cast<const FunctionEntity*>(x->entity);
        if(!ctor->constructor||!ctor->defaulted||ctor->owner!=s.allocator->scope||!ctor->type||ctor->type->param_count||
           (s.heap_init&&s.heap_init!=ctor))return false;
        text_owner_.heap_init=ctor;
        return true;
    }
    bool string_member_template(const FunctionEntity* f,const TemplateDecl& t,unsigned i,const Type*& input) {
        const auto* scope=f->template_parameters;
        const auto* head=HeadOf(f);
        const bool iter=i==30||i==83;
        if(!head||!scope||scope->parent!=text_owner_.narrow->scope||scope->directives||
           !t.parameters||t.parameters->parameters.size!=(iter?2u:1u)||head->count!=t.parameters->parameters.size||
           !head->parameters||head->trailing_pack!=head->count||bool(TemplateConstraint(t))==iter||
           f->odr_use_observations||f->demand_node||f->demand_mark||f->last_demand||f->demands)return false;
        for(unsigned j=0;j<head->count;++j) {
            const auto* w=t.parameters->parameters[j];
            const auto* p=head->parameters[j];
            if(!w||w->kind!=TemplateParameterKind::Type||w->pack||w->default_value||w->parameters||
               w->declarator||!w->specifiers.empty()||bool(w->name)!=(j==0)||!p||p->name!=w->name||
               p->owner!=scope||p->index!=j||p->non_type||p->pack||p->template_template||!p->canonical||
               !same_type(p->type,p->canonical->type)||p->type->kind!=TypeKind::TemplateParameter||
               bool(w->default_type)!=(j!=0)||(head->defaults?head->defaults[j]:nullptr)!=w->default_type||
               (head->default_values&&head->default_values[j]))return false;
            if(!j)input=p->type;
        }
        return input;
    }
    bool string_member(const StringPlan::Row& row,const Binding*& next) {
        using P=StringPlan;
        using K=TokenKind;
        auto& s=text_owner_;
        const unsigned i=row.slot;
        const auto* item=s.written->members[i];
        if(!item||!step(item->location))return false;
        const bool pattern=i==30||i==38||i==83||i==87||i==97;
        if(pattern!=IsTemplateDeclaration(item->kind))return false;
        const auto* t=pattern?static_cast<const TemplateDecl*>(item):nullptr;
        const auto* d=t?t->declaration:item;
        const bool special=row.flags&(P::Constructor|P::Convert);
        if(!d||d->kind!=(special?DeclKind::SpecialMember:DeclKind::Function))return false;
        const auto* m=special?static_cast<const SpecialMemberDecl*>(d):nullptr;
        const auto* fn=special?nullptr:static_cast<const FunctionDecl*>(d);
        const auto* b=m?m->declared:fn->declared;
        const auto* f=function(b);
        const auto* q=m?m->declarator:fn->declarator;
        const auto* body=m?&m->body:&fn->body;
        const auto* scope=s.narrow->scope;
        if(!f||!b||b->kind!=BindingKind::Function||b->entity!=f||!b->name||b->name!=f->name||
           b->access!=(i<22?Access::Private:Access::Public)||b->introduced_by_using||b->invisible||b->hidden||
           b->declared_in!=scope||!binding_identity(b)||!same_type(b->type,f->type)||f->owner!=scope||
           (!pattern&&b!=next)||!q||q->attributes||q->pack!=PackPosition::None||q->abstract||
           q->suffixes.size!=1||q->suffixes[0].kind!=DeclaratorSuffixKind::Function||
           q->suffixes[0].parameters!=f->parameters||RequiresClause(&q->suffixes[0])||
           (m?m->attributes:fn->attributes)||!f->member||f->implicit||f->is_virtual||
           f->is_static!=bool(row.flags&P::Static)||f->explicit_object||f->templated!=pattern||
           bool(f->template_parameters)!=pattern||f->constructor!=bool(row.flags&P::Constructor)||
           f->conversion!=bool(row.flags&P::Convert)||f->is_explicit!=bool(row.flags&P::Explicit)||
           f->destructor||f->nothrow!=bool(row.flags&P::NoThrow)||f->noexcept_pending||
           f->exception_spec!=f->nothrow||graph_.throw_specification(f))return false;
        const bool op=(i>=35&&i<=39)||i==64||i==65||(i>=92&&i<=95);
        if(f->is_operator!=op||f->operator_array||
           (op&&f->operator_token!=(i<=39?K::OP_ASS:i<=65?K::OP_LSQUARE:K::OP_PLUSASS))||
           !explicit_abi_supported(f)||graph_.symbol_attributes(f)||f->gnu_inline||f->always_inline||
           f->overloadable||f->unavailable||f->c_linkage||f->internal_linkage||f->noreturn||
           f->builtin!=BuiltinFunction::None||f->allocation!=AllocationRole::None||f->is_consteval||
           f->is_constexpr||!f->defined||f->used||f->primary||f->instantiated||f->definition_demanded||
           f->explicit_instantiation||f->extern_instantiation||f->explicit_specialization||
           f->contracts||f->befriending||f->defaulted||f->deleted!=(i==29)||f->unanalyzed_body||
           f->constraint_predicate||!s.members.insert(f).second)return false;
        const auto* type=f->type;
        const Type* input=nullptr;
        if(pattern&&!string_member_template(f,*t,i,input))return false;
        if(type->kind!=TypeKind::Function||type->cv||type->variadic||type->param_count>4||
           type->function_cv!=((row.flags&P::ReadOnly)?kConst:0)||
           !string_type(row.types[0],type->element,input)||!f->parameters||f->parameters->ellipsis||
           type->param_count!=f->parameters->parameters.size||bool(f->default_arguments)!=bool(row.defaults)||
           (type->param_count<4&&row.types[type->param_count+1]!=P::End))return false;
        for(unsigned j=0;j<type->param_count;++j)
            if(!type->params||!string_type(row.types[j+1],type->params[j],input)||!string_member_default(f,j,row))
                return false;
        if(i==29) {
            if(!m||m->definition||!m->initializer||m->initializer->kind!=InitializerKind::Delete||
               m->initializer->expression||body->body||f->scope||f->body||f->is_inline||!alloc_quiet(f))return false;
        }else if((m&&(!m->definition||m->initializer))||!body->body||body->try_block||body->reserved_call||
                 bool(body->ctor_initializer)!=f->constructor||body->body->items.size!=row.statements||
                 !f->scope||f->scope->entity!=f||f->scope->parent!=(pattern?f->template_parameters:scope)||
                 f->scope->kind!=ScopeKind::Function||f->scope->directives||f->body!=body||!f->is_inline||
                 !f->inline_member)return false;
        if(!pattern)next=next->next;
        s.methods[i]=f;
        return true;
    }
    bool string_members() {
        auto& s=text_owner_;
        const auto* next=s.narrow->scope->bindings;
        for(unsigned j=0;j<14;++j) {
            if(!next)return false;
            next=next->next;
        }
        for(unsigned j=0;j<127;++j)
            if(!string_member(StringPlan::rows()[j],next))return false;
        if(next||!s.heap_init||s.members.size()!=127)return false;
        s.init=s.methods[23];s.counted=s.methods[31];s.move=s.methods[33];s.data=s.methods[41];
        return true;
    }
